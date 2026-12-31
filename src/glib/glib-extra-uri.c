/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GUri — RFC 3986 URI parsing, building, resolution, escaping and
 * query-parameter helpers compatible with GLib 2.66+.
 */
#include <glib.h>

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

G_DEFINE_QUARK(g-uri-error-quark, g_uri_error)

struct _GUri {
	gint ref_count;
	GUriFlags flags;
	gchar *scheme;
	gchar *user;
	gchar *password;
	gchar *auth_params;
	gchar *userinfo;
	gchar *host;
	gint port;
	gchar *path;
	gchar *query;
	gchar *fragment;
};

static gint dtk_uri_default_port(const gchar *scheme)
{
	if (!scheme)
		return -1;
	if (!g_strcmp0(scheme, "http") || !g_strcmp0(scheme, "ws"))
		return 80;
	if (!g_strcmp0(scheme, "https") || !g_strcmp0(scheme, "wss"))
		return 443;
	if (!g_strcmp0(scheme, "ftp"))
		return 21;
	return -1;
}

static gboolean dtk_uri_has_default_port(GUri *uri)
{
	gint def = dtk_uri_default_port(uri->scheme);
	return def >= 0 && uri->port == def;
}

static gboolean dtk_uri_scheme_normalizes_path(const gchar *scheme)
{
	return !g_strcmp0(scheme, "http") || !g_strcmp0(scheme, "https") ||
	       !g_strcmp0(scheme, "ws") || !g_strcmp0(scheme, "wss") ||
	       !g_strcmp0(scheme, "ftp");
}

static void dtk_uri_rebuild_userinfo(GUri *uri)
{
	g_free(uri->userinfo);
	uri->userinfo = NULL;
	if (!uri->user)
		return;
	GString *s = g_string_new(uri->user);
	if (uri->password) {
		g_string_append_c(s, ':');
		g_string_append(s, uri->password);
	}
	if (uri->auth_params) {
		g_string_append_c(s, ';');
		g_string_append(s, uri->auth_params);
	}
	uri->userinfo = g_string_free(s, FALSE);
}

static void dtk_uri_normalize(GUri *uri)
{
	if (!uri)
		return;
	if (uri->flags & G_URI_FLAGS_SCHEME_NORMALIZE) {
		if (uri->port == -1)
			uri->port = dtk_uri_default_port(uri->scheme);
		if (dtk_uri_scheme_normalizes_path(uri->scheme) && uri->host &&
		    (!uri->path || uri->path[0] == '\0')) {
			g_free(uri->path);
			uri->path = g_strdup("/");
		}
	}
}

static GUri *dtk_uri_alloc(void)
{
	GUri *uri = g_new0(GUri, 1);
	uri->ref_count = 1;
	uri->port = -1;
	return uri;
}

GUri *g_uri_ref(GUri *uri)
{
	if (!uri)
		return NULL;
	__atomic_add_fetch(&uri->ref_count, 1, __ATOMIC_RELAXED);
	return uri;
}

void g_uri_unref(GUri *uri)
{
	if (!uri)
		return;
	if (__atomic_sub_fetch(&uri->ref_count, 1, __ATOMIC_RELAXED) != 0)
		return;
	g_free(uri->scheme);
	g_free(uri->user);
	g_free(uri->password);
	g_free(uri->auth_params);
	g_free(uri->userinfo);
	g_free(uri->host);
	g_free(uri->path);
	g_free(uri->query);
	g_free(uri->fragment);
	g_free(uri);
}

const gchar *g_uri_get_scheme(GUri *uri) { return uri ? uri->scheme : NULL; }
const gchar *g_uri_get_userinfo(GUri *uri) { return uri ? uri->userinfo : NULL; }
const gchar *g_uri_get_user(GUri *uri) { return uri ? uri->user : NULL; }
const gchar *g_uri_get_password(GUri *uri) { return uri ? uri->password : NULL; }
const gchar *g_uri_get_auth_params(GUri *uri) { return uri ? uri->auth_params : NULL; }
const gchar *g_uri_get_host(GUri *uri) { return uri ? uri->host : NULL; }
gint g_uri_get_port(GUri *uri) { return uri ? uri->port : -1; }
const gchar *g_uri_get_path(GUri *uri) { return uri ? uri->path : NULL; }
const gchar *g_uri_get_query(GUri *uri) { return uri ? uri->query : NULL; }
const gchar *g_uri_get_fragment(GUri *uri) { return uri ? uri->fragment : NULL; }
GUriFlags g_uri_get_flags(GUri *uri) { return uri ? uri->flags : 0; }

static gint dtk_hex(gchar c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	return -1;
}

static gboolean dtk_pct_decode_n(const gchar *s, gsize len, gchar **out, gboolean allow_plus,
				 GUriError code, GError **error)
{
	GString *res = g_string_sized_new(len + 8);
	for (gsize i = 0; i < len; i++) {
		if (s[i] == '%' && i + 2 < len) {
			gint hi = dtk_hex(s[i + 1]);
			gint lo = dtk_hex(s[i + 2]);
			if (hi < 0 || lo < 0) {
				g_string_free(res, TRUE);
				if (error && !*error)
					g_set_error_literal(error, G_URI_ERROR, code,
							    "Invalid percent-encoded sequence in URI");
				return FALSE;
			}
			g_string_append_c(res, (gchar)((hi << 4) | lo));
			i += 2;
		} else if (s[i] == '%' && i + 2 >= len) {
			g_string_free(res, TRUE);
			if (error && !*error)
				g_set_error_literal(error, G_URI_ERROR, code,
						    "Truncated percent-encoded sequence in URI");
			return FALSE;
		} else if (allow_plus && s[i] == '+') {
			g_string_append_c(res, ' ');
		} else {
			g_string_append_c(res, s[i]);
		}
	}
	*out = g_string_free(res, FALSE);
	return TRUE;
}

static gboolean dtk_uri_decode_component(const gchar *in, gsize len, gboolean encoded,
					 gboolean www_form, GUriError code,
					 gchar **out, GError **error)
{
	if (encoded) {
		*out = g_strndup(in, len);
		return TRUE;
	}
	return dtk_pct_decode_n(in, len, out, www_form, code, error);
}

typedef struct {
	gboolean has_scheme;
	gboolean has_authority;
	gboolean has_query;
	gboolean has_fragment;
} DTKUriPresence;

/* ------------------------------------------------------------------ */
/* RFC 3986 relative resolution                                         */
/* ------------------------------------------------------------------ */

static gchar *dtk_uri_remove_dot_segments(const gchar *path)
{
	gsize len = path ? strlen(path) : 0;
	gchar *in = g_strndup(path ? path : "", len);
	gchar *out = g_malloc(len + 1);
	gsize olen = 0;
	gchar *p = in;
	while (*p) {
		if (strncmp(p, "../", 3) == 0) {
			p += 3;
		} else if (strncmp(p, "./", 2) == 0) {
			p += 2;
		} else if (strncmp(p, "/./", 3) == 0) {
			p += 2;
		} else if (strcmp(p, "/.") == 0) {
			*p = '/';
			p[1] = '\0';
		} else if (strncmp(p, "/../", 4) == 0) {
			p += 3;
			while (olen > 0 && out[olen - 1] != '/')
				olen--;
			if (olen > 0)
				olen--;
		} else if (strcmp(p, "/..") == 0) {
			p += 3;
			while (olen > 0 && out[olen - 1] != '/')
				olen--;
			if (olen > 0)
				olen--;
			out[olen++] = '/';
		} else if (strcmp(p, ".") == 0 || strcmp(p, "..") == 0) {
			break;
		} else {
			if (*p == '/') {
				out[olen++] = *p++;
			}
			while (*p && *p != '/')
				out[olen++] = *p++;
		}
	}
	out[olen] = '\0';
	g_free(in);
	return out;
}

static gchar *dtk_uri_merge_paths(const GUri *base, const gchar *ref_path)
{
	if (base->host && (!base->path || base->path[0] == '\0'))
		return g_strdup_printf("/%s", ref_path ? ref_path : "");
	const gchar *bp = base->path ? base->path : "";
	const gchar *slash = strrchr(bp, '/');
	if (!slash)
		return g_strdup(ref_path ? ref_path : "");
	return g_strdup_printf("%.*s/%s", (int)(slash - bp), bp, ref_path ? ref_path : "");
}

static DTKUriPresence dtk_uri_parse_ref_parts(const gchar *ref, GUriFlags flags,
					      gboolean *has_scheme,
					      gchar **scheme, gboolean *has_authority,
					      gchar **user, gchar **password,
					      gchar **auth_params, gchar **host,
					      gint *port, gchar **path, gboolean *has_query,
					      gchar **query, gboolean *has_fragment,
					      gchar **fragment, GError **error)
{
	DTKUriPresence pres = { 0 };
	*has_scheme = FALSE;
	*has_authority = FALSE;
	*has_query = FALSE;
	*has_fragment = FALSE;
	*scheme = *user = *password = *auth_params = *host = *path = *query = *fragment = NULL;
	*port = -1;
	const gchar *p = ref;
	const gchar *end = ref + strlen(ref);
	const gchar *colon = memchr(p, ':', (gsize)(end - p));
	if (colon) {
		const gchar *slash = memchr(p, '/', (gsize)(colon - p));
		const gchar *qmark = memchr(p, '?', (gsize)(colon - p));
		const gchar *hash = memchr(p, '#', (gsize)(colon - p));
		if (!slash && !qmark && !hash && colon > p && g_ascii_isalpha(p[0])) {
			gboolean ok = TRUE;
			for (const gchar *q = p + 1; q < colon; q++) {
				gchar c = *q;
				if (!g_ascii_isalnum(c) && c != '+' && c != '-' && c != '.') {
					ok = FALSE;
					break;
				}
			}
			if (ok) {
				*has_scheme = TRUE;
				*scheme = g_ascii_strdown(p, (gssize)(colon - p));
				p = colon + 1;
			}
		}
	}
	const gchar *auth_start = NULL, *auth_end = NULL;
	if (p + 1 < end && p[0] == '/' && p[1] == '/') {
		auth_start = p + 2;
		auth_end = auth_start;
		while (auth_end < end && *auth_end != '/' && *auth_end != '?' && *auth_end != '#')
			auth_end++;
		p = auth_end;
	}
	const gchar *path_start = p;
	const gchar *q = p;
	while (q < end && *q != '?' && *q != '#')
		q++;
	const gchar *path_end = q;
	const gchar *query_start = NULL, *frag_start = NULL;
	const gchar *query_end = NULL;
	if (q < end && *q == '?') {
		*has_query = TRUE;
		query_start = q + 1;
		const gchar *f = query_start;
		while (f < end && *f != '#')
			f++;
		query_end = f;
		if (f < end && *f == '#')
			frag_start = f + 1;
	} else if (q < end && *q == '#') {
		frag_start = q + 1;
		query_end = q;
	}
	if (frag_start) {
		*has_fragment = TRUE;
	}
	if (auth_start) {
		*has_authority = TRUE;
		const gchar *at = NULL;
		for (const gchar *r = auth_start; r < auth_end; r++)
			if (*r == '@')
				at = r;
		const gchar *host_start = auth_start;
		if (at) {
			const gchar *ui = auth_start;
			gsize uilen = (gsize)(at - auth_start);
			gboolean has_pw = (flags & G_URI_FLAGS_HAS_PASSWORD) != 0;
			gboolean has_ap = (flags & G_URI_FLAGS_HAS_AUTH_PARAMS) != 0;
			const gchar *semi = has_ap ? memchr(ui, ';', uilen) : NULL;
			const gchar *cc = has_pw ? memchr(ui, ':', semi ? (gsize)(semi - ui) : uilen) : NULL;
			const gchar *uend = semi ? semi : ui + uilen;
			const gchar *pwend = NULL;
			if (cc) {
				uend = cc;
				const gchar *pws = cc + 1;
				pwend = semi ? semi : ui + uilen;
				gsize pl = (gsize)(pwend - pws);
				if (!dtk_uri_decode_component(pws, pl, (flags & G_URI_FLAGS_ENCODED) != 0,
							      FALSE, G_URI_ERROR_BAD_PASSWORD,
							      password, error))
					goto fail;
			}
			if (!dtk_uri_decode_component(ui, (gsize)(uend - ui),
						      (flags & G_URI_FLAGS_ENCODED) != 0, FALSE,
						      G_URI_ERROR_BAD_USER, user, error))
				goto fail;
			if (semi) {
				const gchar *aps = semi + 1;
				gsize apl = (gsize)((ui + uilen) - aps);
				if (!dtk_uri_decode_component(aps, apl,
							      (flags & G_URI_FLAGS_ENCODED) != 0,
							      FALSE, G_URI_ERROR_BAD_AUTH_PARAMS,
							      auth_params, error))
					goto fail;
			}
			host_start = at + 1;
		}
		if (host_start < auth_end && *host_start == '[') {
			const gchar *close = memchr(host_start, ']', (gsize)(auth_end - host_start));
			if (!close) {
				g_set_error_literal(error, G_URI_ERROR, G_URI_ERROR_BAD_HOST,
						    "Invalid IPv6 host in URI");
				goto fail;
			}
			*host = g_strndup(host_start + 1, (gsize)(close - host_start - 1));
			if (close + 1 < auth_end) {
				if (close[1] != ':') {
					g_set_error_literal(error, G_URI_ERROR, G_URI_ERROR_BAD_HOST,
							    "Invalid characters after bracketed host");
					goto fail;
				}
				const gchar *ps = close + 2;
				gsize plen = (gsize)(auth_end - ps);
				if (plen) {
					guint64 val = 0;
					for (gsize i = 0; i < plen; i++) {
						if (!g_ascii_isdigit(ps[i])) {
							g_set_error_literal(error, G_URI_ERROR,
									    G_URI_ERROR_BAD_PORT,
									    "Invalid port in URI");
							goto fail;
						}
						val = val * 10 + (guint)(ps[i] - '0');
						if (val > 65535) {
							g_set_error_literal(error, G_URI_ERROR,
									    G_URI_ERROR_BAD_PORT,
									    "Port out of range in URI");
							goto fail;
						}
					}
					*port = (gint)val;
				}
			}
		} else {
			const gchar *colon_h = NULL;
			for (const gchar *r = host_start; r < auth_end; r++) {
				if (*r == ':') {
					colon_h = r;
					break;
				}
			}
			if (colon_h && !memchr(colon_h + 1, ':', (gsize)(auth_end - colon_h - 1))) {
				*host = g_strndup(host_start, (gsize)(colon_h - host_start));
				const gchar *ps = colon_h + 1;
				gsize plen = (gsize)(auth_end - ps);
				if (plen) {
					guint64 val = 0;
					for (gsize i = 0; i < plen; i++) {
						if (!g_ascii_isdigit(ps[i])) {
							g_set_error_literal(error, G_URI_ERROR,
									    G_URI_ERROR_BAD_PORT,
									    "Invalid port in URI");
							goto fail;
						}
						val = val * 10 + (guint)(ps[i] - '0');
						if (val > 65535) {
							g_set_error_literal(error, G_URI_ERROR,
									    G_URI_ERROR_BAD_PORT,
									    "Port out of range in URI");
							goto fail;
						}
					}
					*port = (gint)val;
				}
			} else {
				*host = g_strndup(host_start, (gsize)(auth_end - host_start));
			}
		}
		if (!*host)
			*host = g_strdup("");
	}
	gsize plen = (gsize)(path_end - path_start);
	if (auth_start && plen > 0 && path_start[0] != '/') {
		g_set_error_literal(error, G_URI_ERROR, G_URI_ERROR_BAD_PATH,
				    "Path with authority must start with '/'");
		goto fail;
	}
	if (!dtk_uri_decode_component(path_start, plen,
				      (flags & (G_URI_FLAGS_ENCODED | G_URI_FLAGS_ENCODED_PATH)) != 0,
				      FALSE, G_URI_ERROR_BAD_PATH, path, error))
		goto fail;
	if (query_start) {
		gsize qlen = (gsize)(query_end - query_start);
		if (!dtk_uri_decode_component(query_start, qlen,
					      (flags & (G_URI_FLAGS_ENCODED | G_URI_FLAGS_ENCODED_QUERY)) != 0,
					      FALSE, G_URI_ERROR_BAD_QUERY, query, error))
			goto fail;
	}
	if (frag_start) {
		gsize flen = (gsize)(end - frag_start);
		if (!dtk_uri_decode_component(frag_start, flen,
					      (flags & (G_URI_FLAGS_ENCODED | G_URI_FLAGS_ENCODED_FRAGMENT)) != 0,
					      FALSE, G_URI_ERROR_BAD_FRAGMENT, fragment, error))
			goto fail;
	}
	pres.has_scheme = *has_scheme;
	pres.has_authority = *has_authority;
	pres.has_query = *has_query;
	pres.has_fragment = *has_fragment;
	return pres;
fail:
	g_free(*scheme); *scheme = NULL;
	g_free(*user); *user = NULL;
	g_free(*password); *password = NULL;
	g_free(*auth_params); *auth_params = NULL;
	g_free(*host); *host = NULL;
	g_free(*path); *path = NULL;
	g_free(*query); *query = NULL;
	g_free(*fragment); *fragment = NULL;
	return pres;
}

GUri *g_uri_parse(const gchar *uri_string, GUriFlags flags, GError **error)
{
	if (!uri_string) {
		if (error && !*error)
			g_set_error_literal(error, G_URI_ERROR, G_URI_ERROR_FAILED, "URI is NULL");
		return NULL;
	}
	gboolean has_scheme = FALSE, has_auth = FALSE, has_query = FALSE, has_fragment = FALSE;
	gchar *scheme = NULL, *user = NULL, *password = NULL, *auth_params = NULL;
	gchar *host = NULL, *path = NULL, *query = NULL, *fragment = NULL;
	gint port = -1;
	dtk_uri_parse_ref_parts(uri_string, flags, &has_scheme, &scheme, &has_auth, &user,
				&password, &auth_params, &host, &port, &path, &has_query,
				&query, &has_fragment, &fragment, error);
	if (!has_scheme) {
		if (!(error && *error))
			g_set_error_literal(error, G_URI_ERROR, G_URI_ERROR_BAD_SCHEME,
					    "URI is not absolute, and no base URI was provided");
		g_free(scheme); g_free(user); g_free(password); g_free(auth_params);
		g_free(host); g_free(path); g_free(query); g_free(fragment);
		return NULL;
	}
	if (path == NULL) {
		/* Parsing failed; error is already set when error pointer was supplied. */
		g_free(scheme); g_free(user); g_free(password); g_free(auth_params);
		g_free(host); g_free(path); g_free(query); g_free(fragment);
		return NULL;
	}
	GUri *uri = dtk_uri_alloc();
	uri->flags = flags;
	uri->scheme = scheme;
	uri->user = user;
	uri->password = password;
	uri->auth_params = auth_params;
	uri->host = host;
	uri->port = port;
	uri->path = path;
	uri->query = query;
	uri->fragment = fragment;
	dtk_uri_rebuild_userinfo(uri);
	dtk_uri_normalize(uri);
	return uri;
}

GUri *g_uri_parse_relative(GUri *base_uri, const gchar *uri_ref, GUriFlags flags, GError **error)
{
	if (!uri_ref) {
		if (error && !*error)
			g_set_error_literal(error, G_URI_ERROR, G_URI_ERROR_FAILED, "URI reference is NULL");
		return NULL;
	}
	gboolean has_scheme = FALSE, has_auth = FALSE, has_query = FALSE, has_fragment = FALSE;
	gchar *scheme = NULL, *user = NULL, *password = NULL, *auth_params = NULL;
	gchar *host = NULL, *path = NULL, *query = NULL, *fragment = NULL;
	gint port = -1;
	DTKUriPresence pres = dtk_uri_parse_ref_parts(uri_ref, flags, &has_scheme, &scheme, &has_auth,
						      &user, &password, &auth_params, &host, &port,
						      &path, &has_query, &query, &has_fragment,
						      &fragment, error);
	if (error && *error)
		return NULL;
	(void)pres;
	GUri *res = dtk_uri_alloc();
	res->flags = flags;
	if (has_scheme) {
		res->scheme = scheme; scheme = NULL;
		res->user = user; user = NULL;
		res->password = password; password = NULL;
		res->auth_params = auth_params; auth_params = NULL;
		res->host = host; host = NULL;
		res->port = port;
		res->path = path; path = NULL;
		res->query = query; query = NULL;
		res->fragment = fragment; fragment = NULL;
		dtk_uri_rebuild_userinfo(res);
		dtk_uri_normalize(res);
		return res;
	}
	if (!base_uri) {
		g_set_error_literal(error, G_URI_ERROR, G_URI_ERROR_BAD_SCHEME,
				    "Relative URI without base");
		goto out;
	}
	res->scheme = base_uri->scheme ? g_strdup(base_uri->scheme) : NULL;
	if (has_auth) {
		res->user = user; user = NULL;
		res->password = password; password = NULL;
		res->auth_params = auth_params; auth_params = NULL;
		res->host = host; host = NULL;
		res->port = port;
		res->path = path ? dtk_uri_remove_dot_segments(path) : g_strdup("");
		g_free(path); path = NULL;
	} else {
		if (!path || path[0] == '\0') {
			res->host = base_uri->host ? g_strdup(base_uri->host) : NULL;
			res->port = base_uri->port;
			res->user = base_uri->user ? g_strdup(base_uri->user) : NULL;
			res->password = base_uri->password ? g_strdup(base_uri->password) : NULL;
			res->auth_params = base_uri->auth_params ? g_strdup(base_uri->auth_params) : NULL;
			res->path = base_uri->path ? g_strdup(base_uri->path) : g_strdup("");
			if (!has_query) {
				res->query = base_uri->query ? g_strdup(base_uri->query) : NULL;
				has_query = base_uri->query != NULL;
			}
		} else {
			res->host = base_uri->host ? g_strdup(base_uri->host) : NULL;
			res->port = base_uri->port;
			res->user = base_uri->user ? g_strdup(base_uri->user) : NULL;
			res->password = base_uri->password ? g_strdup(base_uri->password) : NULL;
			res->auth_params = base_uri->auth_params ? g_strdup(base_uri->auth_params) : NULL;
			if (path[0] == '/') {
				res->path = dtk_uri_remove_dot_segments(path);
			} else {
				gchar *merged = dtk_uri_merge_paths(base_uri, path);
				res->path = dtk_uri_remove_dot_segments(merged);
				g_free(merged);
			}
			if (has_query) {
				res->query = query; query = NULL;
			}
		}
	}
	if (has_query && query && !res->query) {
		res->query = query; query = NULL;
	} else if (has_query && !query && !res->query && (!path || path[0] == '\0')) {
		res->query = g_strdup("");
	}
	if (has_fragment) {
		res->fragment = fragment; fragment = NULL;
	}
	dtk_uri_rebuild_userinfo(res);
	dtk_uri_normalize(res);
out:
	g_free(scheme); g_free(user); g_free(password); g_free(auth_params);
	g_free(host); g_free(path); g_free(query); g_free(fragment);
	return res;
}

gchar *g_uri_resolve_relative(const gchar *base_uri_string, const gchar *uri_ref,
			      GUriFlags flags, GError **error)
{
	GUri *base = g_uri_parse(base_uri_string, flags, error);
	if (!base)
		return NULL;
	GUri *res = g_uri_parse_relative(base, uri_ref, flags, error);
	g_uri_unref(base);
	if (!res)
		return NULL;
	gchar *str = g_uri_to_string(res);
	g_uri_unref(res);
	return str;
}

/* ------------------------------------------------------------------ */
/* Component encoding and building                                      */
/* ------------------------------------------------------------------ */

static gboolean dtk_char_unreserved(guchar c)
{
	return g_ascii_isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~';
}

static gchar *dtk_escape_bytes(const guchar *data, gsize len, const gchar *reserved,
			       gboolean allow_utf8)
{
	GString *out = g_string_sized_new(len * 3);
	for (gsize i = 0; i < len; i++) {
		guchar c = data[i];
		if (dtk_char_unreserved(c) || (reserved && strchr(reserved, (gchar)c)) ||
		    (allow_utf8 && c >= 0x80)) {
			g_string_append_c(out, (gchar)c);
		} else {
			g_string_append_printf(out, "%%%02X", c);
		}
	}
	return g_string_free(out, FALSE);
}

static gchar *dtk_escape_component(const gchar *value, GUriFlags flags, GUriFlags encoded_flag,
				   const gchar *reserved)
{
	if (!value)
		return NULL;
	if ((flags & G_URI_FLAGS_ENCODED) || (flags & encoded_flag)) {
		/* Already encoded; keep as-is. */
		return g_strdup(value);
	}
	return dtk_escape_bytes((const guchar *)value, strlen(value), reserved, TRUE);
}

static gchar *dtk_uri_build_userinfo(const GUri *uri)
{
	if (!uri->user)
		return NULL;
	GString *s = g_string_new(NULL);
	gchar *u = dtk_escape_component(uri->user, uri->flags, 0, G_URI_RESERVED_CHARS_ALLOWED_IN_USERINFO);
	g_string_append(s, u ? u : "");
	g_free(u);
	if (uri->password) {
		g_string_append_c(s, ':');
		gchar *p = dtk_escape_component(uri->password, uri->flags, 0,
						G_URI_RESERVED_CHARS_ALLOWED_IN_USERINFO);
		g_string_append(s, p ? p : "");
		g_free(p);
	}
	if (uri->auth_params) {
		g_string_append_c(s, ';');
		gchar *a = dtk_escape_component(uri->auth_params, uri->flags, 0,
						G_URI_RESERVED_CHARS_ALLOWED_IN_USERINFO);
		g_string_append(s, a ? a : "");
		g_free(a);
	}
	return g_string_free(s, FALSE);
}

char *g_uri_to_string_partial(GUri *uri, GUriHideFlags hide)
{
	if (!uri)
		return NULL;
	GString *s = g_string_new(NULL);
	if (uri->scheme) {
		g_string_append(s, uri->scheme);
		g_string_append_c(s, ':');
	}
	if (uri->host) {
		g_string_append(s, "//");
		if (uri->user && !(hide & G_URI_HIDE_USERINFO)) {
			if (hide & (G_URI_HIDE_PASSWORD | G_URI_HIDE_AUTH_PARAMS)) {
				GUri copy = *uri;
				if (hide & G_URI_HIDE_PASSWORD)
					copy.password = NULL;
				if (hide & G_URI_HIDE_AUTH_PARAMS)
					copy.auth_params = NULL;
				gchar *ui = dtk_uri_build_userinfo(&copy);
				g_string_append(s, ui ? ui : "");
				g_free(ui);
			} else {
				gchar *ui = dtk_uri_build_userinfo(uri);
				g_string_append(s, ui ? ui : "");
				g_free(ui);
			}
			g_string_append_c(s, '@');
		}
		if (strchr(uri->host, ':')) {
			g_string_append_c(s, '[');
			g_string_append(s, uri->host);
			g_string_append_c(s, ']');
		} else {
			g_string_append(s, uri->host);
		}
		if (uri->port != -1 &&
		    !((uri->flags & G_URI_FLAGS_SCHEME_NORMALIZE) && dtk_uri_has_default_port(uri))) {
			g_string_append_printf(s, ":%d", uri->port);
		}
	}
	if (uri->path) {
		gboolean encoded = (uri->flags & G_URI_FLAGS_ENCODED) || (uri->flags & G_URI_FLAGS_ENCODED_PATH);
		gchar *path_str;
		if (encoded) {
			path_str = g_strdup(uri->path);
		} else {
			/* Keep '/' and path-allowed pchar characters. */
			path_str = dtk_escape_bytes((const guchar *)uri->path, strlen(uri->path),
						    G_URI_RESERVED_CHARS_ALLOWED_IN_PATH, TRUE);
		}
		if (uri->host && path_str[0] && path_str[0] != '/') {
			g_string_append_c(s, '/');
		}
		g_string_append(s, path_str);
		g_free(path_str);
	}
	if (uri->query && !(hide & G_URI_HIDE_QUERY)) {
		g_string_append_c(s, '?');
		gchar *q = dtk_escape_component(uri->query, uri->flags, G_URI_FLAGS_ENCODED_QUERY,
						G_URI_RESERVED_CHARS_ALLOWED_IN_PATH "?");
		g_string_append(s, q ? q : "");
		g_free(q);
	}
	if (uri->fragment && !(hide & G_URI_HIDE_FRAGMENT)) {
		g_string_append_c(s, '#');
		gchar *f = dtk_escape_component(uri->fragment, uri->flags,
						G_URI_FLAGS_ENCODED_FRAGMENT, NULL);
		/* Fragment allows pchar / ? */
		if (!(uri->flags & (G_URI_FLAGS_ENCODED | G_URI_FLAGS_ENCODED_FRAGMENT))) {
			g_free(f);
			f = dtk_escape_bytes((const guchar *)uri->fragment, strlen(uri->fragment),
					     G_URI_RESERVED_CHARS_ALLOWED_IN_PATH "?", TRUE);
		}
		g_string_append(s, f ? f : "");
		g_free(f);
	}
	return g_string_free(s, FALSE);
}

char *g_uri_to_string(GUri *uri)
{
	return g_uri_to_string_partial(uri, G_URI_HIDE_NONE);
}

static GUri *dtk_uri_build_common(GUriFlags flags, const gchar *scheme, const gchar *user,
				  const gchar *password, const gchar *auth_params,
				  const gchar *host, gint port, const gchar *path,
				  const gchar *query, const gchar *fragment)
{
	GUri *uri = dtk_uri_alloc();
	uri->flags = flags;
	uri->scheme = scheme ? g_ascii_strdown(scheme, -1) : NULL;
	uri->user = user ? g_strdup(user) : NULL;
	if (password) {
		uri->password = g_strdup(password);
		uri->flags |= G_URI_FLAGS_HAS_PASSWORD;
	}
	if (auth_params) {
		uri->auth_params = g_strdup(auth_params);
		uri->flags |= G_URI_FLAGS_HAS_AUTH_PARAMS;
	}
	uri->host = host ? g_strdup(host) : NULL;
	uri->port = port;
	uri->path = path ? g_strdup(path) : g_strdup("");
	uri->query = query ? g_strdup(query) : NULL;
	uri->fragment = fragment ? g_strdup(fragment) : NULL;
	dtk_uri_rebuild_userinfo(uri);
	dtk_uri_normalize(uri);
	return uri;
}

GUri *g_uri_build(GUriFlags flags, const gchar *scheme, const gchar *userinfo, const gchar *host,
		  gint port, const gchar *path, const gchar *query, const gchar *fragment)
{
	if (!userinfo) {
		return dtk_uri_build_common(flags, scheme, NULL, NULL, NULL, host, port, path, query,
					    fragment);
	}
	const gchar *semi = memchr(userinfo, ';', strlen(userinfo));
	const gchar *colon = NULL;
	gsize ulen = strlen(userinfo);
	if (flags & G_URI_FLAGS_HAS_PASSWORD) {
		colon = memchr(userinfo, ':', semi ? (size_t)(semi - userinfo) : ulen);
	}
	gchar *user = NULL, *password = NULL, *auth = NULL;
	if (colon) {
		gsize maxu = semi ? (gsize)(semi - userinfo) : ulen;
		user = g_strndup(userinfo, (gsize)(colon - userinfo));
		password = g_strndup(colon + 1, (gsize)((userinfo + maxu) - (colon + 1)));
	} else if (semi) {
		user = g_strndup(userinfo, (gsize)(semi - userinfo));
	} else {
		user = g_strdup(userinfo);
	}
	if (semi)
		auth = g_strdup(semi + 1);
	GUri *uri = dtk_uri_build_common(flags, scheme, user, password, auth, host, port, path,
					 query, fragment);
	g_free(user);
	g_free(password);
	g_free(auth);
	return uri;
}

GUri *g_uri_build_with_user(GUriFlags flags, const gchar *scheme, const gchar *user,
			    const gchar *password, const gchar *auth_params, const gchar *host,
			    gint port, const gchar *path, const gchar *query, const gchar *fragment)
{
	return dtk_uri_build_common(flags, scheme, user, password, auth_params, host, port, path,
				    query, fragment);
}

/* ------------------------------------------------------------------ */
/* Split/join helpers                                                   */
/* ------------------------------------------------------------------ */

gboolean g_uri_is_valid(const gchar *uri_string, GUriFlags flags, GError **error)
{
	GUri *u = g_uri_parse(uri_string, flags, error);
	if (!u)
		return FALSE;
	g_uri_unref(u);
	return TRUE;
}

gboolean g_uri_split(const gchar *uri_ref, GUriFlags flags, gchar **scheme, gchar **userinfo,
		     gchar **host, gint *port, gchar **path, gchar **query, gchar **fragment,
		     GError **error)
{
	GUri *u = g_uri_parse(uri_ref, flags, error);
	if (!u)
		return FALSE;
	if (scheme) *scheme = u->scheme ? g_strdup(u->scheme) : NULL;
	if (userinfo) *userinfo = u->userinfo ? g_strdup(u->userinfo) : NULL;
	if (host) *host = u->host ? g_strdup(u->host) : NULL;
	if (port) *port = u->port;
	if (path) *path = u->path ? g_strdup(u->path) : NULL;
	if (query) *query = u->query ? g_strdup(u->query) : NULL;
	if (fragment) *fragment = u->fragment ? g_strdup(u->fragment) : NULL;
	g_uri_unref(u);
	return TRUE;
}

gboolean g_uri_split_with_user(const gchar *uri_ref, GUriFlags flags, gchar **scheme, gchar **user,
			       gchar **password, gchar **auth_params, gchar **host, gint *port,
			       gchar **path, gchar **query, gchar **fragment, GError **error)
{
	GUri *u = g_uri_parse(uri_ref, flags, error);
	if (!u)
		return FALSE;
	if (scheme) *scheme = u->scheme ? g_strdup(u->scheme) : NULL;
	if (user) *user = u->user ? g_strdup(u->user) : NULL;
	if (password) *password = u->password ? g_strdup(u->password) : NULL;
	if (auth_params) *auth_params = u->auth_params ? g_strdup(u->auth_params) : NULL;
	if (host) *host = u->host ? g_strdup(u->host) : NULL;
	if (port) *port = u->port;
	if (path) *path = u->path ? g_strdup(u->path) : NULL;
	if (query) *query = u->query ? g_strdup(u->query) : NULL;
	if (fragment) *fragment = u->fragment ? g_strdup(u->fragment) : NULL;
	g_uri_unref(u);
	return TRUE;
}

gboolean g_uri_split_network(const gchar *uri_string, GUriFlags flags, gchar **scheme, gchar **host,
			     gint *port, GError **error)
{
	GUri *u = g_uri_parse(uri_string, flags, error);
	if (!u)
		return FALSE;
	if (!u->host) {
		g_set_error_literal(error, G_URI_ERROR, G_URI_ERROR_FAILED,
				    "URI does not have a network component");
		g_uri_unref(u);
		return FALSE;
	}
	if (scheme) *scheme = u->scheme ? g_strdup(u->scheme) : NULL;
	if (host) *host = g_strdup(u->host);
	if (port) *port = u->port;
	g_uri_unref(u);
	return TRUE;
}

gchar *g_uri_join(GUriFlags flags, const gchar *scheme, const gchar *userinfo, const gchar *host,
		  gint port, const gchar *path, const gchar *query, const gchar *fragment)
{
	GUri *u = g_uri_build(flags, scheme, userinfo, host, port, path, query, fragment);
	if (!u)
		return NULL;
	gchar *s = g_uri_to_string(u);
	g_uri_unref(u);
	return s;
}

gchar *g_uri_join_with_user(GUriFlags flags, const gchar *scheme, const gchar *user,
			    const gchar *password, const gchar *auth_params, const gchar *host,
			    gint port, const gchar *path, const gchar *query, const gchar *fragment)
{
	GUri *u = g_uri_build_with_user(flags, scheme, user, password, auth_params, host, port,
					path, query, fragment);
	if (!u)
		return NULL;
	gchar *s = g_uri_to_string(u);
	g_uri_unref(u);
	return s;
}

/* ------------------------------------------------------------------ */
/* Escaping / unescaping                                                */
/* ------------------------------------------------------------------ */

char *g_uri_escape_string(const char *unescaped, const char *reserved_chars_allowed,
			  gboolean allow_utf8)
{
	if (!unescaped)
		return NULL;
	return dtk_escape_bytes((const guchar *)unescaped, strlen(unescaped),
				reserved_chars_allowed, allow_utf8);
}

static gchar *dtk_uri_unescape_common(const char *escaped, gssize length, const char *illegal,
				      gboolean nul_terminate, GError **error,
				      gboolean *had_error)
{
	if (had_error)
		*had_error = FALSE;
	if (!escaped) {
		if (error && !*error)
			g_set_error_literal(error, G_URI_ERROR, G_URI_ERROR_FAILED, "Input is NULL");
		if (had_error)
			*had_error = TRUE;
		return NULL;
	}
	if (length < 0)
		length = (gssize)strlen(escaped);
	GString *out = g_string_sized_new((gsize)length + 1);
	for (gsize i = 0; i < (gsize)length; i++) {
		guchar c;
		if (escaped[i] == '%') {
			if (i + 2 >= (gsize)length) {
				g_string_free(out, TRUE);
				if (had_error) *had_error = TRUE;
				if (error && !*error)
					g_set_error_literal(error, G_URI_ERROR, G_URI_ERROR_FAILED,
							    "Invalid percent-encoded sequence");
				return NULL;
			}
			gint hi = dtk_hex(escaped[i + 1]);
			gint lo = dtk_hex(escaped[i + 2]);
			if (hi < 0 || lo < 0) {
				g_string_free(out, TRUE);
				if (had_error) *had_error = TRUE;
				if (error && !*error)
					g_set_error_literal(error, G_URI_ERROR, G_URI_ERROR_FAILED,
							    "Invalid percent-encoded sequence");
				return NULL;
			}
			c = (guchar)((hi << 4) | lo);
			i += 2;
		} else {
			c = (guchar)escaped[i];
		}
		if (c == 0 || (illegal && strchr(illegal, (gchar)c))) {
			g_string_free(out, TRUE);
			if (had_error) *had_error = TRUE;
			if (error && !*error)
				g_set_error_literal(error, G_URI_ERROR, G_URI_ERROR_FAILED,
						    "Illegal character in escaped string");
			return NULL;
		}
		g_string_append_c(out, (gchar)c);
	}
	if (!nul_terminate) {
		/* Callers using segment g_memdup from GString still get NUL. */
	}
	return g_string_free(out, FALSE);
}

char *g_uri_unescape_string(const char *escaped_string, const char *illegal_characters)
{
	return dtk_uri_unescape_common(escaped_string, -1, illegal_characters, TRUE, NULL, NULL);
}

char *g_uri_unescape_segment(const char *escaped_string, const char *escaped_string_end,
			     const char *illegal_characters)
{
	if (!escaped_string)
		return NULL;
	gssize len = -1;
	if (escaped_string_end)
		len = (gssize)(escaped_string_end - escaped_string);
	return dtk_uri_unescape_common(escaped_string, len, illegal_characters, FALSE, NULL, NULL);
}

GBytes *g_uri_unescape_bytes(const char *escaped_string, gssize length,
			     const char *illegal_characters, GError **error)
{
	if (!escaped_string && length > 0) {
		if (error && !*error)
			g_set_error_literal(error, G_URI_ERROR, G_URI_ERROR_FAILED, "Input is NULL");
		return NULL;
	}
	if (!escaped_string)
		return g_bytes_new(NULL, 0);
	gssize len = length < 0 ? (gssize)strlen(escaped_string) : length;
	GString *out = g_string_sized_new((gsize)len + 1);
	for (gsize i = 0; i < (gsize)len; i++) {
		guchar c;
		if (escaped_string[i] == '%') {
			if (i + 2 >= (gsize)len) {
				g_string_free(out, TRUE);
				if (error && !*error)
					g_set_error_literal(error, G_URI_ERROR, G_URI_ERROR_FAILED,
							    "Invalid percent-encoded sequence");
				return NULL;
			}
			gint hi = dtk_hex(escaped_string[i + 1]);
			gint lo = dtk_hex(escaped_string[i + 2]);
			if (hi < 0 || lo < 0) {
				g_string_free(out, TRUE);
				if (error && !*error)
					g_set_error_literal(error, G_URI_ERROR, G_URI_ERROR_FAILED,
							    "Invalid percent-encoded sequence");
				return NULL;
			}
			c = (guchar)((hi << 4) | lo);
			i += 2;
		} else {
			c = (guchar)escaped_string[i];
		}
		if (illegal_characters && strchr(illegal_characters, (gchar)c)) {
			g_string_free(out, TRUE);
			if (error && !*error)
				g_set_error_literal(error, G_URI_ERROR, G_URI_ERROR_FAILED,
						    "Illegal character in escaped string");
			return NULL;
		}
		g_string_append_c(out, (gchar)c);
	}
	gsize n = out->len;
	gchar *data = g_string_free(out, FALSE);
	GBytes *bytes = g_bytes_new_take(data, n);
	return bytes;
}

const gchar *g_uri_peek_scheme(const gchar *uri)
{
	static _Thread_local gchar scheme_buf[64];
	if (!uri || !g_ascii_isalpha(uri[0]))
		return NULL;
	gsize i = 1;
	for (; uri[i]; i++) {
		gchar c = uri[i];
		if (c == ':')
			break;
		if (!g_ascii_isalnum(c) && c != '+' && c != '-' && c != '.')
			return NULL;
		if (i >= sizeof(scheme_buf) - 1)
			return NULL;
	}
	if (uri[i] != ':' || i == 0)
		return NULL;
	for (gsize j = 0; j < i; j++)
		scheme_buf[j] = g_ascii_tolower(uri[j]);
	scheme_buf[i] = '\0';
	return scheme_buf;
}

gchar *g_uri_parse_scheme(const gchar *uri)
{
	const gchar *s = g_uri_peek_scheme(uri);
	return s ? g_strdup(s) : NULL;
}

/* ------------------------------------------------------------------ */
/* Query parameter parsing                                              */
/* ------------------------------------------------------------------ */

typedef struct {
	const gchar *params;
	gssize length;
	const gchar *separators;
	GUriParamsFlags flags;
	gsize pos;
	gboolean finished;
} DTKUriParamsIterState;

_Static_assert(sizeof(DTKUriParamsIterState) <= sizeof(((GUriParamsIter *)0)->dummy3) + 3 * sizeof(void *),
	       "GUriParamsIter state must fit");

static void dtk_params_iter_setup(GUriParamsIter *iter, const gchar *params, gssize length,
				  const gchar *separators, GUriParamsFlags flags)
{
	memset(iter, 0, sizeof(*iter));
	if (length < 0 && params)
		length = (gssize)strlen(params);
	DTKUriParamsIterState st;
	memset(&st, 0, sizeof(st));
	st.params = params ? params : "";
	st.length = params ? length : 0;
	st.separators = separators ? separators : "&";
	st.flags = flags;
	memcpy(iter->dummy3, &st, sizeof(st));
}

void g_uri_params_iter_init(GUriParamsIter *iter, const gchar *params, gssize length,
			    const gchar *separators, GUriParamsFlags flags)
{
	if (!iter)
		return;
	dtk_params_iter_setup(iter, params, length, separators, flags);
}

gboolean g_uri_params_iter_next(GUriParamsIter *iter, gchar **attribute, gchar **value,
				GError **error)
{
	if (attribute) *attribute = NULL;
	if (value) *value = NULL;
	if (!iter)
		return FALSE;
	DTKUriParamsIterState st;
	memcpy(&st, iter->dummy3, sizeof(st));
	if (st.finished || !st.params || st.pos >= (gsize)st.length)
		return FALSE;
	while (st.pos < (gsize)st.length &&
	       strchr(st.separators, st.params[st.pos]))
		st.pos++;
	if (st.pos >= (gsize)st.length) {
		st.finished = TRUE;
		memcpy(iter->dummy3, &st, sizeof(st));
		return FALSE;
	}
	gsize start = st.pos;
	while (st.pos < (gsize)st.length && !strchr(st.separators, st.params[st.pos]))
		st.pos++;
	gsize end = st.pos;
	const gchar *eq = memchr(st.params + start, '=', end - start);
	gsize alen = eq ? (gsize)(eq - (st.params + start)) : end - start;
	const gchar *vstart = eq ? eq + 1 : NULL;
	gsize vlen = eq ? end - (gsize)(vstart - st.params) : 0;
	if (vlen > 0)
		vlen = end - (gsize)(vstart - st.params);
	gboolean www = (st.flags & G_URI_PARAMS_WWW_FORM) != 0;
	gchar *attr = NULL;
	if (!dtk_pct_decode_n(st.params + start, alen, &attr, www, G_URI_ERROR_FAILED, error)) {
		memcpy(iter->dummy3, &st, sizeof(st));
		return FALSE;
	}
	if (st.flags & G_URI_PARAMS_CASE_INSENSITIVE)
		for (gchar *p = attr; *p; p++)
			*p = g_ascii_tolower(*p);
	gchar *val = NULL;
	if (vstart) {
		if (!dtk_pct_decode_n(vstart, vlen, &val, www, G_URI_ERROR_FAILED, error)) {
			g_free(attr);
			memcpy(iter->dummy3, &st, sizeof(st));
			return FALSE;
		}
	}
	if (attribute) *attribute = attr; else g_free(attr);
	if (value) *value = val; else g_free(val);
	memcpy(iter->dummy3, &st, sizeof(st));
	return TRUE;
}

GHashTable *g_uri_parse_params(const gchar *params, gssize length, const gchar *separators,
			       GUriParamsFlags flags, GError **error)
{
	if (!params) {
		if (error && !*error)
			g_set_error_literal(error, G_URI_ERROR, G_URI_ERROR_FAILED, "params is NULL");
		return NULL;
	}
	GHashTable *table = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
	GUriParamsIter iter;
	g_uri_params_iter_init(&iter, params, length, separators, flags);
	for (;;) {
		gchar *key = NULL, *val = NULL;
		if (!g_uri_params_iter_next(&iter, &key, &val, error)) {
			if (error && *error) {
				g_hash_table_unref(table);
				return NULL;
			}
			break;
		}
		/* Preserve the first value for duplicate attribute names. */
		if (!g_hash_table_contains(table, key))
			g_hash_table_insert(table, key, val ? val : g_strdup(""));
		else {
			g_free(key);
			g_free(val);
		}
	}
	return table;
}
