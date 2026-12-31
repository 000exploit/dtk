/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK GChecksum (MD5, SHA-1, SHA-256) and GBase64.
 * MD5/SHA-1/SHA-256 follow the public FIPS/RFC algorithm descriptions
 * (RFC 1321, FIPS 180-4); SHA-384/SHA-512 are not implemented.
 */
#include <glib.h>

#include <string.h>

/* ------------------------------------------------------------------ */
/* MD5                                                                 */
/* ------------------------------------------------------------------ */

typedef struct {
	guint32 a, b, c, d;
	guint64 total;
	guint8 buf[64];
	guint buflen;
} DTKMD5;

static const guint32 dtk_md5_k[64] = {
	0xd76aa478u, 0xe8c7b756u, 0x242070dbu, 0xc1bdceeeu, 0xf57c0fafu, 0x4787c62au,
	0xa8304613u, 0xfd469501u, 0x698098d8u, 0x8b44f7afu, 0xffff5bb1u, 0x895cd7beu,
	0x6b901122u, 0xfd987193u, 0xa679438eu, 0x49b40821u, 0xf61e2562u, 0xc040b340u,
	0x265e5a51u, 0xe9b6c7aau, 0xd62f105du, 0x02441453u, 0xd8a1e681u, 0xe7d3fbc8u,
	0x21e1cde6u, 0xc33707d6u, 0xf4d50d87u, 0x455a14edu, 0xa9e3e905u, 0xfcefa3f8u,
	0x676f02d9u, 0x8d2a4c8au, 0xfffa3942u, 0x8771f681u, 0x6d9d6122u, 0xfde5380cu,
	0xa4beea44u, 0x4bdecfa9u, 0xf6bb4b60u, 0xbebfbc70u, 0x289b7ec6u, 0xeaa127fau,
	0xd4ef3085u, 0x04881d05u, 0xd9d4d039u, 0xe6db99e5u, 0x1fa27cf8u, 0xc4ac5665u,
	0xf4292244u, 0x432aff97u, 0xab9423a7u, 0xfc93a039u, 0x655b59c3u, 0x8f0ccc92u,
	0xffeff47du, 0x85845dd1u, 0x6fa87e4fu, 0xfe2ce6e0u, 0xa3014314u, 0x4e0811a1u,
	0xf7537e82u, 0xbd3af235u, 0x2ad7d2bbu, 0xeb86d391u,
};
static const guint8 dtk_md5_s[64] = { 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21 };

static inline guint32 dtk_rotl32(guint32 x, guint n)
{
	return (x << n) | (x >> (32 - n));
}

static inline guint32 dtk_rotr32(guint32 x, guint n)
{
	return (x >> n) | (x << (32 - n));
}

static void dtk_md5_transform(DTKMD5 *ctx, const guint8 block[64])
{
	guint32 m[16];
	for (guint i = 0; i < 16; i++)
		m[i] = (guint32)block[i * 4] | ((guint32)block[i * 4 + 1] << 8) |
		       ((guint32)block[i * 4 + 2] << 16) | ((guint32)block[i * 4 + 3] << 24);
	guint32 a = ctx->a, b = ctx->b, c = ctx->c, d = ctx->d;
	for (guint i = 0; i < 64; i++) {
		guint32 f;
		guint g;
		if (i < 16) {
			f = (b & c) | (~b & d);
			g = i;
		} else if (i < 32) {
			f = (d & b) | (~d & c);
			g = (5 * i + 1) & 15;
		} else if (i < 48) {
			f = b ^ c ^ d;
			g = (3 * i + 5) & 15;
		} else {
			f = c ^ (b | ~d);
			g = (7 * i) & 15;
		}
		guint32 tmp = d;
		d = c;
		c = b;
		b = b + dtk_rotl32(a + f + dtk_md5_k[i] + m[g], dtk_md5_s[i]);
		a = tmp;
	}
	ctx->a += a;
	ctx->b += b;
	ctx->c += c;
	ctx->d += d;
}

static void dtk_md5_init(DTKMD5 *ctx)
{
	ctx->a = 0x67452301u;
	ctx->b = 0xefcdab89u;
	ctx->c = 0x98badcfeu;
	ctx->d = 0x10325476u;
	ctx->total = 0;
	ctx->buflen = 0;
}

static void dtk_md5_update(DTKMD5 *ctx, const guint8 *data, gsize len)
{
	ctx->total += len;
	while (len > 0) {
		gsize take = 64 - ctx->buflen;
		if (take > len)
			take = len;
		memcpy(ctx->buf + ctx->buflen, data, take);
		ctx->buflen += (guint)take;
		data += take;
		len -= take;
		if (ctx->buflen == 64) {
			dtk_md5_transform(ctx, ctx->buf);
			ctx->buflen = 0;
		}
	}
}

static void dtk_md5_final(DTKMD5 *ctx, guint8 digest[16])
{
	guint64 bits = ctx->total * 8;
	guint8 pad[72];
	gsize padlen = ctx->buflen < 56 ? 56 - ctx->buflen : 120 - ctx->buflen;
	memset(pad, 0, sizeof(pad));
	pad[0] = 0x80;
	dtk_md5_update(ctx, pad, padlen);
	for (guint i = 0; i < 8; i++)
		pad[i] = (guint8)(bits >> (8 * i));
	dtk_md5_update(ctx, pad, 8);
	guint32 vals[4] = { ctx->a, ctx->b, ctx->c, ctx->d };
	for (guint i = 0; i < 4; i++)
		for (guint j = 0; j < 4; j++)
			digest[i * 4 + j] = (guint8)(vals[i] >> (8 * j));
}

/* ------------------------------------------------------------------ */
/* SHA-1                                                               */
/* ------------------------------------------------------------------ */

typedef struct {
	guint32 state[5];
	guint64 total;
	guint8 buf[64];
	guint buflen;
} DTKSHA1;

static void dtk_sha1_transform(DTKSHA1 *ctx, const guint8 block[64])
{
	guint32 w[80];
	for (guint i = 0; i < 16; i++)
		w[i] = ((guint32)block[i * 4] << 24) | ((guint32)block[i * 4 + 1] << 16) |
		       ((guint32)block[i * 4 + 2] << 8) | (guint32)block[i * 4 + 3];
	for (guint i = 16; i < 80; i++)
		w[i] = dtk_rotl32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
	guint32 a = ctx->state[0], b = ctx->state[1], c = ctx->state[2];
	guint32 d = ctx->state[3], e = ctx->state[4];
	for (guint i = 0; i < 80; i++) {
		guint32 f, k;
		if (i < 20) {
			f = (b & c) | ((~b) & d);
			k = 0x5a827999u;
		} else if (i < 40) {
			f = b ^ c ^ d;
			k = 0x6ed9eba1u;
		} else if (i < 60) {
			f = (b & c) | (b & d) | (c & d);
			k = 0x8f1bbcdcu;
		} else {
			f = b ^ c ^ d;
			k = 0xca62c1d6u;
		}
		guint32 temp = dtk_rotl32(a, 5) + f + e + k + w[i];
		e = d;
		d = c;
		c = dtk_rotl32(b, 30);
		b = a;
		a = temp;
	}
	ctx->state[0] += a;
	ctx->state[1] += b;
	ctx->state[2] += c;
	ctx->state[3] += d;
	ctx->state[4] += e;
}

static void dtk_sha1_init(DTKSHA1 *ctx)
{
	ctx->state[0] = 0x67452301u;
	ctx->state[1] = 0xefcdab89u;
	ctx->state[2] = 0x98badcfeu;
	ctx->state[3] = 0x10325476u;
	ctx->state[4] = 0xc3d2e1f0u;
	ctx->total = 0;
	ctx->buflen = 0;
}

static void dtk_sha1_update(DTKSHA1 *ctx, const guint8 *data, gsize len)
{
	ctx->total += len;
	while (len > 0) {
		gsize take = 64 - ctx->buflen;
		if (take > len)
			take = len;
		memcpy(ctx->buf + ctx->buflen, data, take);
		ctx->buflen += (guint)take;
		data += take;
		len -= take;
		if (ctx->buflen == 64) {
			dtk_sha1_transform(ctx, ctx->buf);
			ctx->buflen = 0;
		}
	}
}

static void dtk_sha1_final(DTKSHA1 *ctx, guint8 digest[20])
{
	guint64 bits = ctx->total * 8;
	guint8 pad[72];
	gsize padlen = ctx->buflen < 56 ? 56 - ctx->buflen : 120 - ctx->buflen;
	memset(pad, 0, sizeof(pad));
	pad[0] = 0x80;
	dtk_sha1_update(ctx, pad, padlen);
	for (guint i = 0; i < 8; i++)
		pad[i] = (guint8)(bits >> (56 - 8 * i));
	dtk_sha1_update(ctx, pad, 8);
	for (guint i = 0; i < 5; i++)
		for (guint j = 0; j < 4; j++)
			digest[i * 4 + j] = (guint8)(ctx->state[i] >> (24 - 8 * j));
}

/* ------------------------------------------------------------------ */
/* SHA-256                                                             */
/* ------------------------------------------------------------------ */

typedef struct {
	guint32 state[8];
	guint64 total;
	guint8 buf[64];
	guint buflen;
} DTKSHA256;

static const guint32 dtk_sha256_k[64] = {
	0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u,
	0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
	0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u,
	0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
	0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
	0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
	0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu,
	0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
	0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au,
	0x5b9cca4fu, 0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
	0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
};

static void dtk_sha256_transform(DTKSHA256 *ctx, const guint8 block[64])
{
	guint32 w[64];
	for (guint i = 0; i < 16; i++)
		w[i] = ((guint32)block[i * 4] << 24) | ((guint32)block[i * 4 + 1] << 16) |
		       ((guint32)block[i * 4 + 2] << 8) | (guint32)block[i * 4 + 3];
	for (guint i = 16; i < 64; i++) {
		guint32 s0 = dtk_rotr32(w[i - 15], 7) ^ dtk_rotr32(w[i - 15], 18) ^
			     (w[i - 15] >> 3);
		guint32 s1 = dtk_rotr32(w[i - 2], 17) ^ dtk_rotr32(w[i - 2], 19) ^
			     (w[i - 2] >> 10);
		w[i] = w[i - 16] + s0 + w[i - 7] + s1;
	}
	guint32 a = ctx->state[0], b = ctx->state[1], c = ctx->state[2];
	guint32 d = ctx->state[3], e = ctx->state[4], f = ctx->state[5];
	guint32 g = ctx->state[6], h = ctx->state[7];
	for (guint i = 0; i < 64; i++) {
		guint32 S1 = dtk_rotr32(e, 6) ^ dtk_rotr32(e, 11) ^ dtk_rotr32(e, 25);
		guint32 ch = (e & f) ^ ((~e) & g);
		guint32 temp1 = h + S1 + ch + dtk_sha256_k[i] + w[i];
		guint32 S0 = dtk_rotr32(a, 2) ^ dtk_rotr32(a, 13) ^ dtk_rotr32(a, 22);
		guint32 maj = (a & b) ^ (a & c) ^ (b & c);
		guint32 temp2 = S0 + maj;
		h = g;
		g = f;
		f = e;
		e = d + temp1;
		d = c;
		c = b;
		b = a;
		a = temp1 + temp2;
	}
	ctx->state[0] += a;
	ctx->state[1] += b;
	ctx->state[2] += c;
	ctx->state[3] += d;
	ctx->state[4] += e;
	ctx->state[5] += f;
	ctx->state[6] += g;
	ctx->state[7] += h;
}

static void dtk_sha256_init(DTKSHA256 *ctx)
{
	static const guint32 init[8] = {
		0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
		0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
	};
	memcpy(ctx->state, init, sizeof(init));
	ctx->total = 0;
	ctx->buflen = 0;
}

static void dtk_sha256_update(DTKSHA256 *ctx, const guint8 *data, gsize len)
{
	ctx->total += len;
	while (len > 0) {
		gsize take = 64 - ctx->buflen;
		if (take > len)
			take = len;
		memcpy(ctx->buf + ctx->buflen, data, take);
		ctx->buflen += (guint)take;
		data += take;
		len -= take;
		if (ctx->buflen == 64) {
			dtk_sha256_transform(ctx, ctx->buf);
			ctx->buflen = 0;
		}
	}
}

static void dtk_sha256_final(DTKSHA256 *ctx, guint8 digest[32])
{
	guint64 bits = ctx->total * 8;
	guint8 pad[72];
	gsize padlen = ctx->buflen < 56 ? 56 - ctx->buflen : 120 - ctx->buflen;
	memset(pad, 0, sizeof(pad));
	pad[0] = 0x80;
	dtk_sha256_update(ctx, pad, padlen);
	for (guint i = 0; i < 8; i++)
		pad[i] = (guint8)(bits >> (56 - 8 * i));
	dtk_sha256_update(ctx, pad, 8);
	for (guint i = 0; i < 8; i++)
		for (guint j = 0; j < 4; j++)
			digest[i * 4 + j] = (guint8)(ctx->state[i] >> (24 - 8 * j));
}

/* ------------------------------------------------------------------ */
/* GChecksum public API                                                */
/* ------------------------------------------------------------------ */

struct _GChecksum {
	GChecksumType type;
	union {
		DTKMD5 md5;
		DTKSHA1 sha1;
		DTKSHA256 sha256;
	} u;
	gchar hex[65];
	gboolean hex_valid;
};

gssize g_checksum_type_get_length(GChecksumType checksum_type)
{
	switch (checksum_type) {
	case G_CHECKSUM_MD5: return 16;
	case G_CHECKSUM_SHA1: return 20;
	case G_CHECKSUM_SHA256: return 32;
	case G_CHECKSUM_SHA512: return 64;
	case G_CHECKSUM_SHA384: return 48;
	default: return -1;
	}
}

static void dtk_checksum_reset_state(GChecksum *c)
{
	c->hex_valid = FALSE;
	switch (c->type) {
	case G_CHECKSUM_MD5: dtk_md5_init(&c->u.md5); break;
	case G_CHECKSUM_SHA1: dtk_sha1_init(&c->u.sha1); break;
	case G_CHECKSUM_SHA256: dtk_sha256_init(&c->u.sha256); break;
	default: break;
	}
}

GChecksum *g_checksum_new(GChecksumType checksum_type)
{
	if (checksum_type != G_CHECKSUM_MD5 && checksum_type != G_CHECKSUM_SHA1 &&
	    checksum_type != G_CHECKSUM_SHA256)
		return NULL;
	GChecksum *c = g_malloc0(sizeof(*c));
	c->type = checksum_type;
	dtk_checksum_reset_state(c);
	return c;
}

void g_checksum_reset(GChecksum *checksum)
{
	if (checksum)
		dtk_checksum_reset_state(checksum);
}

GChecksum *g_checksum_copy(const GChecksum *checksum)
{
	if (!checksum)
		return NULL;
	GChecksum *c = g_malloc(sizeof(*c));
	memcpy(c, checksum, sizeof(*c));
	return c;
}

void g_checksum_free(GChecksum *checksum)
{
	g_free(checksum);
}

void g_checksum_update(GChecksum *checksum, const guchar *data, gssize length)
{
	if (!checksum || !data || length <= 0)
		return;
	checksum->hex_valid = FALSE;
	switch (checksum->type) {
	case G_CHECKSUM_MD5: dtk_md5_update(&checksum->u.md5, data, (gsize)length); break;
	case G_CHECKSUM_SHA1: dtk_sha1_update(&checksum->u.sha1, data, (gsize)length); break;
	case G_CHECKSUM_SHA256: dtk_sha256_update(&checksum->u.sha256, data, (gsize)length); break;
	default: break;
	}
}

void g_checksum_get_digest(GChecksum *checksum, guint8 *buffer, gsize *digest_len)
{
	if (!checksum || !buffer)
		return;
	guint8 digest[32];
	gsize len = 0;
	switch (checksum->type) {
	case G_CHECKSUM_MD5:
		{
			DTKMD5 copy = checksum->u.md5;
			dtk_md5_final(&copy, digest);
			len = 16;
		}
		break;
	case G_CHECKSUM_SHA1:
		{
			DTKSHA1 copy = checksum->u.sha1;
			dtk_sha1_final(&copy, digest);
			len = 20;
		}
		break;
	case G_CHECKSUM_SHA256:
		{
			DTKSHA256 copy = checksum->u.sha256;
			dtk_sha256_final(&copy, digest);
			len = 32;
		}
		break;
	default:
		break;
	}
	if (digest_len && *digest_len < len)
		len = *digest_len;
	memcpy(buffer, digest, len);
	if (digest_len)
		*digest_len = len;
}

const gchar *g_checksum_get_string(GChecksum *checksum)
{
	if (!checksum)
		return NULL;
	if (!checksum->hex_valid) {
		guint8 digest[32];
		gsize len = sizeof(digest);
		g_checksum_get_digest(checksum, digest, &len);
		static const char hexdig[] = "0123456789abcdef";
		for (gsize i = 0; i < len; i++) {
			checksum->hex[i * 2] = hexdig[digest[i] >> 4];
			checksum->hex[i * 2 + 1] = hexdig[digest[i] & 0x0f];
		}
		checksum->hex[len * 2] = '\0';
		checksum->hex_valid = TRUE;
	}
	return checksum->hex;
}

gchar *g_compute_checksum_for_data(GChecksumType checksum_type, const guchar *data,
				   gsize length)
{
	GChecksum *c = g_checksum_new(checksum_type);
	if (!c)
		return NULL;
	if (data && length)
		g_checksum_update(c, data, (gssize)length);
	gchar *res = g_strdup(g_checksum_get_string(c));
	g_checksum_free(c);
	return res;
}

gchar *g_compute_checksum_for_string(GChecksumType checksum_type, const gchar *str,
				     gssize length)
{
	if (!str)
		return NULL;
	if (length < 0)
		length = (gssize)strlen(str);
	return g_compute_checksum_for_data(checksum_type, (const guchar *)str,
					   (gsize)length);
}

gchar *g_compute_checksum_for_bytes(GChecksumType checksum_type, GBytes *data)
{
	if (!data)
		return NULL;
	gsize size = 0;
	gconstpointer ptr = g_bytes_get_data(data, &size);
	return g_compute_checksum_for_data(checksum_type, ptr, size);
}

/* ------------------------------------------------------------------ */
/* Base64                                                              */
/* ------------------------------------------------------------------ */

static const gchar dtk_b64_alphabet[] =
	"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

gchar *g_base64_encode(const guchar *data, gsize len)
{
	if (len == 0 || !data)
		return g_strdup("");
	gsize out_len = ((len + 2) / 3) * 4;
	gchar *out = g_malloc(out_len + 1);
	gsize o = 0;
	gsize i = 0;
	while (i + 3 <= len) {
		guint32 v = ((guint32)data[i] << 16) | ((guint32)data[i + 1] << 8) |
			    data[i + 2];
		out[o++] = dtk_b64_alphabet[(v >> 18) & 63];
		out[o++] = dtk_b64_alphabet[(v >> 12) & 63];
		out[o++] = dtk_b64_alphabet[(v >> 6) & 63];
		out[o++] = dtk_b64_alphabet[v & 63];
		i += 3;
	}
	gsize rem = len - i;
	if (rem == 1) {
		guint32 v = (guint32)data[i] << 16;
		out[o++] = dtk_b64_alphabet[(v >> 18) & 63];
		out[o++] = dtk_b64_alphabet[(v >> 12) & 63];
		out[o++] = '=';
		out[o++] = '=';
	} else if (rem == 2) {
		guint32 v = ((guint32)data[i] << 16) | ((guint32)data[i + 1] << 8);
		out[o++] = dtk_b64_alphabet[(v >> 18) & 63];
		out[o++] = dtk_b64_alphabet[(v >> 12) & 63];
		out[o++] = dtk_b64_alphabet[(v >> 6) & 63];
		out[o++] = '=';
	}
	out[o] = '\0';
	return out;
}

static gint dtk_b64_value(gchar c)
{
	if (c >= 'A' && c <= 'Z') return c - 'A';
	if (c >= 'a' && c <= 'z') return c - 'a' + 26;
	if (c >= '0' && c <= '9') return c - '0' + 52;
	if (c == '+') return 62;
	if (c == '/') return 63;
	return -1;
}

guchar *g_base64_decode(const gchar *text, gsize *out_len)
{
	if (!text) {
		if (out_len) *out_len = 0;
		return NULL;
	}
	gsize len = strlen(text);
	guchar *out = g_malloc(len / 4 * 3 + 4);
	gsize o = 0;
	gint state = 0;
	guint32 save = 0;
	for (gsize i = 0; i < len; i++) {
		gchar c = text[i];
		if (c == '=' || g_ascii_isspace(c))
			continue;
		gint v = dtk_b64_value(c);
		if (v < 0)
			continue;
		switch (state) {
		case 0:
			save = (guint32)v << 2;
			state = 1;
			break;
		case 1:
			out[o++] = (guchar)(save | ((guint32)v >> 4));
			save = ((guint32)v & 0x0f) << 4;
			state = 2;
			break;
		case 2:
			out[o++] = (guchar)(save | ((guint32)v >> 2));
			save = ((guint32)v & 0x03) << 6;
			state = 3;
			break;
		case 3:
			out[o++] = (guchar)(save | (guint32)v);
			state = 0;
			break;
		}
	}
	out[o] = '\0';
	if (out_len)
		*out_len = o;
	return out;
}

guchar *g_base64_decode_inplace(gchar *text, gsize *out_len)
{
	gsize len = 0;
	guchar *decoded = g_base64_decode(text, &len);
	if (decoded) {
		memcpy(text, decoded, len);
		g_free(decoded);
	}
	if (out_len)
		*out_len = len;
	return (guchar *)text;
}
