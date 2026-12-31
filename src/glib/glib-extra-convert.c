/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GLib extra conversion helpers: iconv-backed g_convert, streaming Base64,
 * HMAC (MD5/SHA-1/SHA-256 via GChecksum) and hostname classification helpers.
 */
#include <glib.h>

#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <iconv.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* g_convert                                                            */
/* ------------------------------------------------------------------ */

G_DEFINE_QUARK(g-convert-error-quark, g_convert_error)

GIConv g_iconv_open(const gchar *to_codeset, const gchar *from_codeset)
{
	if (!to_codeset || !from_codeset)
		return (GIConv)-1;
	iconv_t cd = iconv_open(to_codeset, from_codeset);
	return (GIConv)cd;
}

gsize g_iconv(GIConv converter, gchar **inbuf, gsize *inbytes_left, gchar **outbuf,
	      gsize *outbytes_left)
{
	iconv_t cd = (iconv_t)converter;
	if (cd == (iconv_t)-1)
		return (gsize)-1;
	return iconv(cd, inbuf, inbytes_left, outbuf, outbytes_left);
}

gint g_iconv_close(GIConv converter)
{
	iconv_t cd = (iconv_t)converter;
	if (cd == (iconv_t)-1)
		return 0;
	return iconv_close(cd);
}

gchar *g_convert(const gchar *str, gssize len, const gchar *to_codeset, const gchar *from_codeset,
		 gsize *bytes_read, gsize *bytes_written, GError **error)
{
	if (bytes_read)
		*bytes_read = 0;
	if (bytes_written)
		*bytes_written = 0;
	if (!str || !to_codeset || !from_codeset) {
		if (error && !*error)
			g_set_error_literal(error, G_CONVERT_ERROR, G_CONVERT_ERROR_FAILED,
					    "Invalid conversion arguments");
		return NULL;
	}
	gsize in_len = len < 0 ? strlen(str) : (gsize)len;
	if (strlen(to_codeset) == 0 || strlen(from_codeset) == 0) {
		if (error && !*error)
			g_set_error_literal(error, G_CONVERT_ERROR, G_CONVERT_ERROR_NO_CONVERSION,
					    "Empty charset name");
		return NULL;
	}
	iconv_t cd = iconv_open(to_codeset, from_codeset);
	if (cd == (iconv_t)-1) {
		if (error && !*error)
			g_set_error(error, G_CONVERT_ERROR, G_CONVERT_ERROR_NO_CONVERSION,
				    "Conversion from character set '%s' to '%s' is not supported",
				    from_codeset, to_codeset);
		return NULL;
	}
	/* Worst case expansion for multi-byte/stateful targets. */
	gsize cap = in_len * 4 + 64;
	if (cap < in_len + 64)
		cap = in_len + 64;
	gchar *out = g_malloc(cap + 8);
	gsize out_cap = cap;
	char *in_ptr = (char *)(guintptr)str;
	gsize in_left = in_len;
	char *out_ptr = out;
	gsize out_left = out_cap;
	gboolean ok = TRUE;
	GConvertError err_code = G_CONVERT_ERROR_FAILED;
	while (in_left > 0) {
		size_t rc = iconv(cd, &in_ptr, &in_left, &out_ptr, &out_left);
		if (rc != (size_t)-1)
			break;
		if (errno == E2BIG) {
			gsize used = (gsize)(out_ptr - out);
			if (out_cap > G_MAXSIZE / 2) {
				ok = FALSE;
				err_code = G_CONVERT_ERROR_NO_MEMORY;
				break;
			}
			out_cap *= 2;
			out = g_realloc(out, out_cap + 8);
			out_ptr = out + used;
			out_left = out_cap - used;
			continue;
		}
		if (errno == EILSEQ) {
			ok = FALSE;
			err_code = G_CONVERT_ERROR_ILLEGAL_SEQUENCE;
			break;
		}
		if (errno == EINVAL) {
			ok = FALSE;
			err_code = G_CONVERT_ERROR_PARTIAL_INPUT;
			break;
		}
		ok = FALSE;
		err_code = G_CONVERT_ERROR_FAILED;
		break;
	}
	if (ok) {
		/* Flush any shift state. */
		size_t rc = iconv(cd, NULL, NULL, &out_ptr, &out_left);
		if (rc == (size_t)-1 && errno == E2BIG) {
			gsize used = (gsize)(out_ptr - out);
			gchar *new_out = g_realloc(out, out_cap + 64);
			out = new_out;
			out_ptr = out + used;
			out_left = out_cap + 64 - used;
			out_cap += 64;
			rc = iconv(cd, NULL, NULL, &out_ptr, &out_left);
		}
		(void)rc;
	}
	gsize produced = (gsize)(out_ptr - out);
	gsize consumed = in_len - in_left;
	iconv_close(cd);
	if (!ok) {
		g_free(out);
		if (bytes_read)
			*bytes_read = consumed;
		if (error && !*error)
			g_set_error(error, G_CONVERT_ERROR, err_code,
				    "Error converting from '%s' to '%s'", from_codeset, to_codeset);
		return NULL;
	}
	out[produced] = '\0';
	if (bytes_read)
		*bytes_read = consumed;
	if (bytes_written)
		*bytes_written = produced;
	return out;
}

gchar *g_convert_with_fallback(const gchar *str, gssize len, const gchar *to_codeset,
			       const gchar *from_codeset, const gchar *fallback,
			       gsize *bytes_read, gsize *bytes_written, GError **error)
{
	if (!str || !to_codeset || !from_codeset) {
		if (error && !*error)
			g_set_error_literal(error, G_CONVERT_ERROR, G_CONVERT_ERROR_FAILED,
					    "Invalid conversion arguments");
		return NULL;
	}
	gsize in_len = len < 0 ? strlen(str) : (gsize)len;
	iconv_t cd = iconv_open(to_codeset, from_codeset);
	if (cd == (iconv_t)-1) {
		if (error && !*error)
			g_set_error(error, G_CONVERT_ERROR, G_CONVERT_ERROR_NO_CONVERSION,
				    "Conversion from character set '%s' to '%s' is not supported",
				    from_codeset, to_codeset);
		return NULL;
	}
	gsize fb_conv_len = 0;
	gchar *fb_conv = NULL;
	if (fallback && *fallback) {
		gsize dummy1 = 0, dummy2 = 0;
		GError *local = NULL;
		fb_conv = g_convert(fallback, -1, to_codeset, "UTF-8", &dummy1, &dummy2, &local);
		if (!fb_conv) {
			g_clear_error(&local);
			fb_conv = g_strdup(fallback);
		}
		fb_conv_len = strlen(fb_conv);
	}
	gsize cap = in_len * 4 + 128 + (fallback ? strlen(fallback) * 4 + 16 : 0);
	gchar *out = g_malloc(cap + 8);
	gsize out_cap = cap;
	char *in_ptr = (char *)(guintptr)str;
	gsize in_left = in_len;
	char *out_ptr = out;
	gsize out_left = out_cap;
	gboolean ok = TRUE;
	while (in_left > 0) {
		size_t rc = iconv(cd, &in_ptr, &in_left, &out_ptr, &out_left);
		if (rc != (size_t)-1)
			break;
		if (errno == E2BIG) {
			gsize used = (gsize)(out_ptr - out);
			if (out_cap > G_MAXSIZE / 2) { ok = FALSE; break; }
			out_cap *= 2;
			out = g_realloc(out, out_cap + 8);
			out_ptr = out + used;
			out_left = out_cap - used;
			continue;
		}
		if (errno == EILSEQ) {
			/* Skip one invalid byte and emit fallback. */
			in_ptr++;
			in_left--;
			if (fb_conv_len > out_left) {
				gsize used = (gsize)(out_ptr - out);
				gsize need = used + fb_conv_len + 64;
				out = g_realloc(out, need + 8);
				out_cap = need;
				out_ptr = out + used;
				out_left = out_cap - used;
			}
			if (fb_conv && fb_conv_len) {
				memcpy(out_ptr, fb_conv, fb_conv_len);
				out_ptr += fb_conv_len;
				out_left -= fb_conv_len;
			}
			/* Reset converter state after illegal sequence. */
			iconv(cd, NULL, NULL, NULL, NULL);
			continue;
		}
		if (errno == EINVAL) {
			in_ptr++;
			in_left--;
			if (fb_conv_len > out_left) {
				gsize used = (gsize)(out_ptr - out);
				gsize need = used + fb_conv_len + 64;
				out = g_realloc(out, need + 8);
				out_cap = need;
				out_ptr = out + used;
				out_left = out_cap - used;
			}
			if (fb_conv && fb_conv_len) {
				memcpy(out_ptr, fb_conv, fb_conv_len);
				out_ptr += fb_conv_len;
				out_left -= fb_conv_len;
			}
			continue;
		}
		ok = FALSE;
		break;
	}
	gsize produced = (gsize)(out_ptr - out);
	gsize consumed = in_len - in_left;
	iconv_close(cd);
	g_free(fb_conv);
	if (!ok) {
		g_free(out);
		if (error && !*error)
			g_set_error_literal(error, G_CONVERT_ERROR, G_CONVERT_ERROR_FAILED,
					    "Conversion failed");
		return NULL;
	}
	out[produced] = '\0';
	if (bytes_read)
		*bytes_read = consumed;
	if (bytes_written)
		*bytes_written = produced;
	return out;
}

/* ------------------------------------------------------------------ */
/* Streaming Base64                                                     */
/* ------------------------------------------------------------------ */

static const gchar dtk_b64_alpha[] =
	"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

gsize g_base64_encode_step(const guchar *in, gsize len, gboolean break_lines, gchar *out,
			   gint *state, gint *save)
{
	(void)break_lines;
	if (!state || !save)
		return 0;
	gsize written = 0;
	guint pending = (guint)(*state & 0xff);
	for (gsize i = 0; i < len; i++) {
		guint32 buf = (guint32)(*save & 0x00ffffff);
		buf |= (guint32)in[i] << (16 - 8 * pending);
		pending++;
		if (pending == 3) {
			if (out) {
				out[written++] = dtk_b64_alpha[(buf >> 18) & 63];
				out[written++] = dtk_b64_alpha[(buf >> 12) & 63];
				out[written++] = dtk_b64_alpha[(buf >> 6) & 63];
				out[written++] = dtk_b64_alpha[buf & 63];
			} else {
				written += 4;
			}
			pending = 0;
			buf = 0;
		}
		*save = (gint)(buf & 0x00ffffff);
		*state = (gint)pending;
	}
	return written;
}

gsize g_base64_encode_close(gboolean break_lines, gchar *out, gint *state, gint *save)
{
	(void)break_lines;
	if (!state || !save)
		return 0;
	gsize written = 0;
	guint pending = (guint)(*state & 0xff);
	guint32 buf = (guint32)(*save & 0x00ffffff);
	if (pending == 1) {
		guint32 v = buf & 0xffff0000u;
		if (out) {
			out[written++] = dtk_b64_alpha[(v >> 18) & 63];
			out[written++] = dtk_b64_alpha[(v >> 12) & 63];
			out[written++] = '=';
			out[written++] = '=';
		} else {
			written += 4;
		}
	} else if (pending == 2) {
		if (out) {
			out[written++] = dtk_b64_alpha[(buf >> 18) & 63];
			out[written++] = dtk_b64_alpha[(buf >> 12) & 63];
			out[written++] = dtk_b64_alpha[(buf >> 6) & 63];
			out[written++] = '=';
		} else {
			written += 4;
		}
	}
	*state = 0;
	*save = 0;
	return written;
}

static gint dtk_b64_val(gchar c)
{
	if (c >= 'A' && c <= 'Z') return c - 'A';
	if (c >= 'a' && c <= 'z') return c - 'a' + 26;
	if (c >= '0' && c <= '9') return c - '0' + 52;
	if (c == '+') return 62;
	if (c == '/') return 63;
	return -1;
}

gsize g_base64_decode_step(const gchar *in, gsize len, guchar *out, gint *state, guint *save)
{
	if (!state || !save)
		return 0;
	gsize written = 0;
	guint acc = *save & 0x00ffffff;
	guint n = (guint)(*state & 0xff); /* number of valid chars accumulated, 0..3 */
	for (gsize i = 0; i < len; i++) {
		gchar c = in[i];
		if (c == '=') {
			/* Emit the remaining partial group (if any) and stop. */
			if (n == 2) {
				guchar b = (guchar)((acc >> 4) & 0xff);
				if (out)
					out[written] = b;
				written++;
			} else if (n == 3) {
				guchar b0 = (guchar)((acc >> 10) & 0xff);
				guchar b1 = (guchar)((acc >> 2) & 0xff);
				if (out) {
					out[written] = b0;
					out[written + 1] = b1;
				}
				written += 2;
			}
			n = 0;
			acc = 0;
			continue;
		}
		gint val = dtk_b64_val(c);
		if (val < 0)
			continue;
		acc = (acc << 6) | (guint)val;
		n++;
		if (n == 4) {
			if (out) {
				out[written++] = (guchar)((acc >> 16) & 0xff);
				out[written++] = (guchar)((acc >> 8) & 0xff);
				out[written++] = (guchar)(acc & 0xff);
			} else {
				written += 3;
			}
			n = 0;
			acc = 0;
		}
	}
	*save = acc & 0x00ffffff;
	*state = (gint)n;
	return written;
}

/* ------------------------------------------------------------------ */
/* HMAC                                                                 */
/* ------------------------------------------------------------------ */

struct _GHmac {
	GChecksumType type;
	gsize digest_len;
	gsize block_size;
	GChecksum *inner;
	GChecksum *outer;
	gchar *hex;
	gint ref_count;
};

static gsize dtk_hash_len(GChecksumType t)
{
	switch (t) {
	case G_CHECKSUM_MD5: return 16;
	case G_CHECKSUM_SHA1: return 20;
	case G_CHECKSUM_SHA256: return 32;
	default: return 0;
	}
}

static gsize dtk_hash_block(GChecksumType t)
{
	switch (t) {
	case G_CHECKSUM_MD5:
	case G_CHECKSUM_SHA1:
	case G_CHECKSUM_SHA256:
		return 64;
	default: return 0;
	}
}

GHmac *g_hmac_new(GChecksumType digest_type, const guchar *key, gsize key_len)
{
	gsize dlen = dtk_hash_len(digest_type);
	gsize block = dtk_hash_block(digest_type);
	if (dlen == 0 || block == 0)
		return NULL;
	if (!key && key_len > 0)
		return NULL;
	guint8 k[64];
	memset(k, 0, sizeof(k));
	if (key_len > block) {
		GChecksum *c = g_checksum_new(digest_type);
		if (!c)
			return NULL;
		if (key && key_len)
			g_checksum_update(c, key, (gssize)key_len);
		gsize n = dlen;
		g_checksum_get_digest(c, k, &n);
		g_checksum_free(c);
	} else if (key && key_len > 0) {
		memcpy(k, key, key_len);
	}
	guint8 ipad[64], opad[64];
	for (gsize i = 0; i < block; i++) {
		ipad[i] = k[i] ^ 0x36;
		opad[i] = k[i] ^ 0x5c;
	}
	GHmac *hmac = g_new0(GHmac, 1);
	hmac->type = digest_type;
	hmac->digest_len = dlen;
	hmac->block_size = block;
	hmac->ref_count = 1;
	hmac->inner = g_checksum_new(digest_type);
	hmac->outer = g_checksum_new(digest_type);
	if (!hmac->inner || !hmac->outer) {
		if (hmac->inner)
			g_checksum_free(hmac->inner);
		if (hmac->outer)
			g_checksum_free(hmac->outer);
		g_free(hmac);
		return NULL;
	}
	g_checksum_update(hmac->inner, ipad, (gssize)block);
	g_checksum_update(hmac->outer, opad, (gssize)block);
	return hmac;
}

GHmac *g_hmac_ref(GHmac *hmac)
{
	if (!hmac)
		return NULL;
	__atomic_add_fetch(&hmac->ref_count, 1, __ATOMIC_RELAXED);
	return hmac;
}

void g_hmac_unref(GHmac *hmac)
{
	if (!hmac)
		return;
	if (__atomic_sub_fetch(&hmac->ref_count, 1, __ATOMIC_RELAXED) != 0)
		return;
	g_checksum_free(hmac->inner);
	g_checksum_free(hmac->outer);
	g_free(hmac->hex);
	g_free(hmac);
}

GHmac *g_hmac_copy(const GHmac *hmac)
{
	if (!hmac)
		return NULL;
	GHmac *copy = g_new0(GHmac, 1);
	copy->type = hmac->type;
	copy->digest_len = hmac->digest_len;
	copy->block_size = hmac->block_size;
	copy->ref_count = 1;
	copy->inner = g_checksum_copy(hmac->inner);
	copy->outer = g_checksum_copy(hmac->outer);
	copy->hex = hmac->hex ? g_strdup(hmac->hex) : NULL;
	if (!copy->inner || !copy->outer) {
		g_hmac_unref(copy);
		return NULL;
	}
	return copy;
}

void g_hmac_update(GHmac *hmac, const guchar *data, gssize length)
{
	if (!hmac || !data || length == 0)
		return;
	g_checksum_update(hmac->inner, data, length);
	g_free(hmac->hex);
	hmac->hex = NULL;
}

void g_hmac_get_digest(GHmac *hmac, guint8 *buffer, gsize *digest_len)
{
	if (!hmac || !buffer)
		return;
	guint8 inner_digest[64];
	gsize inner_len = sizeof(inner_digest);
	GChecksum *inner_copy = g_checksum_copy(hmac->inner);
	g_checksum_get_digest(inner_copy, inner_digest, &inner_len);
	g_checksum_free(inner_copy);
	GChecksum *outer_copy = g_checksum_copy(hmac->outer);
	g_checksum_update(outer_copy, inner_digest, (gssize)inner_len);
	guint8 final_digest[64];
	gsize final_len = sizeof(final_digest);
	g_checksum_get_digest(outer_copy, final_digest, &final_len);
	g_checksum_free(outer_copy);
	gsize n = final_len;
	if (digest_len && *digest_len < n)
		n = *digest_len;
	memcpy(buffer, final_digest, n);
	if (digest_len)
		*digest_len = n;
}

const gchar *g_hmac_get_string(GHmac *hmac)
{
	if (!hmac)
		return NULL;
	if (!hmac->hex) {
		guint8 digest[64];
		gsize len = sizeof(digest);
		g_hmac_get_digest(hmac, digest, &len);
		static const char hexdig[] = "0123456789abcdef";
		hmac->hex = g_malloc(len * 2 + 1);
		for (gsize i = 0; i < len; i++) {
			hmac->hex[i * 2] = hexdig[digest[i] >> 4];
			hmac->hex[i * 2 + 1] = hexdig[digest[i] & 0x0f];
		}
		hmac->hex[len * 2] = '\0';
	}
	return hmac->hex;
}

gchar *g_compute_hmac_for_data(GChecksumType digest_type, const guchar *key, gsize key_len,
			       const guchar *data, gsize length)
{
	GHmac *h = g_hmac_new(digest_type, key, key_len);
	if (!h)
		return NULL;
	if (data && length)
		g_hmac_update(h, data, (gssize)length);
	gchar *res = g_strdup(g_hmac_get_string(h));
	g_hmac_unref(h);
	return res;
}

gchar *g_compute_hmac_for_string(GChecksumType digest_type, const guchar *key, gsize key_len,
				 const gchar *str, gssize length)
{
	if (!str)
		return NULL;
	if (length < 0)
		length = (gssize)strlen(str);
	return g_compute_hmac_for_data(digest_type, key, key_len, (const guchar *)str,
				       (gsize)length);
}

gchar *g_compute_hmac_for_bytes(GChecksumType digest_type, GBytes *key, GBytes *data)
{
	if (!key || !data)
		return NULL;
	gsize klen = 0, dlen = 0;
	const guchar *k = g_bytes_get_data(key, &klen);
	const guchar *d = g_bytes_get_data(data, &dlen);
	return g_compute_hmac_for_data(digest_type, k, klen, d, dlen);
}

/* ------------------------------------------------------------------ */
/* Hostname helpers (ASCII / IP classification; IDNA is passthrough)   */
/* ------------------------------------------------------------------ */

gboolean g_hostname_is_non_ascii(const gchar *hostname)
{
	if (!hostname)
		return FALSE;
	for (const guchar *p = (const guchar *)hostname; *p; p++)
		if (*p >= 0x80)
			return TRUE;
	return FALSE;
}

gboolean g_hostname_is_ascii_encoded(const gchar *hostname)
{
	if (!hostname)
		return FALSE;
	const gchar *p = hostname;
	while (*p) {
		const gchar *dot = strchr(p, '.');
		gsize len = dot ? (gsize)(dot - p) : strlen(p);
		if (len >= 4 && (p[0] == 'x' || p[0] == 'X') && (p[1] == 'n' || p[1] == 'N') &&
		    p[2] == '-' && p[3] == '-')
			return TRUE;
		if (!dot)
			break;
		p = dot + 1;
	}
	return FALSE;
}

gboolean g_hostname_is_ip_address(const gchar *hostname)
{
	if (!hostname || !*hostname)
		return FALSE;
	guint8 buf[16];
	if (inet_pton(AF_INET, hostname, buf) == 1)
		return TRUE;
	if (inet_pton(AF_INET6, hostname, buf) == 1)
		return TRUE;
	/* IPv6 with scope id / brackets handled in some upstream builds; reject here. */
	return FALSE;
}

gchar *g_hostname_to_ascii(const gchar *hostname)
{
	if (!hostname)
		return NULL;
	/* DTK has no IDNA punycode table; preserve ASCII and reject non-ASCII input. */
	if (g_hostname_is_non_ascii(hostname))
		return NULL;
	return g_strdup(hostname);
}

gchar *g_hostname_to_unicode(const gchar *hostname)
{
	if (!hostname)
		return NULL;
	if (g_hostname_is_non_ascii(hostname))
		return NULL;
	return g_strdup(hostname);
}
