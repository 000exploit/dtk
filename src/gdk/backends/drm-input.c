/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * DTK DRM backend evdev input discovery and reading.
 *
 * Opens /dev/input/event* devices read-only and non-blocking (or explicit
 * paths from DTK_DRM_INPUT_DEVICE, comma separated; "none" disables input,
 * as does DTK_DRM_NO_INPUT).  It never grabs devices or creates uinput
 * nodes.  Supported sources: relative mice (REL_X/REL_Y/wheel + BTN_*),
 * absolute touchscreens (ABS_X/ABS_Y or ABS_MT_POSITION_X/Y + BTN_TOUCH or
 * ABS_MT_TRACKING_ID) and US-layout keyboards with modifier tracking.
 */
#include "drm-private.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

typedef struct {
	int fd;
	char path[64];
	DtkDrmEvdevParser parser;
} DtkDrmInputDevice;

struct _DtkDrmInput {
	int width;
	int height;
	guint count;
	DtkDrmInputDevice devices[DTK_DRM_MAX_INPUT_DEVICES];
};

static gboolean evdev_test_bit(const unsigned long *bits, size_t nbits, int bit)
{
	if (!bits || bit < 0)
		return FALSE;
	size_t words = nbits / (8 * sizeof(unsigned long));
	if ((size_t)bit >= words * 8 * sizeof(unsigned long))
		return FALSE;
	size_t word = (size_t)bit / (8 * sizeof(unsigned long));
	size_t shift = (size_t)bit % (8 * sizeof(unsigned long));
	return ((bits[word] >> shift) & 1UL) != 0;
}

static void query_abs_range(int fd, int code, int *min_out, int *max_out)
{
	struct input_absinfo info;
	memset(&info, 0, sizeof(info));
	if (code >= 0 && ioctl(fd, EVIOCGABS(code), &info) == 0 && info.maximum > info.minimum) {
		*min_out = info.minimum;
		*max_out = info.maximum;
	} else {
		*min_out = 0;
		*max_out = 1;
	}
}

static gboolean input_open_device(DtkDrmInput *in, const char *path)
{
	if (!in || !path || !*path)
		return FALSE;
	if (in->count >= DTK_DRM_MAX_INPUT_DEVICES)
		return FALSE;
	int fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if (fd < 0)
		return FALSE;

	unsigned long evbits[(EV_MAX / (8 * sizeof(unsigned long))) + 2];
	unsigned long keybits[(KEY_MAX / (8 * sizeof(unsigned long))) + 2];
	unsigned long absbits[(ABS_MAX / (8 * sizeof(unsigned long))) + 2];
	unsigned long relbits[(REL_MAX / (8 * sizeof(unsigned long))) + 2];
	memset(evbits, 0, sizeof(evbits));
	memset(keybits, 0, sizeof(keybits));
	memset(absbits, 0, sizeof(absbits));
	memset(relbits, 0, sizeof(relbits));
	if (ioctl(fd, EVIOCGBIT(0, sizeof(evbits)), evbits) < 0) {
		close(fd);
		return FALSE;
	}
	(void)ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keybits)), keybits);
	(void)ioctl(fd, EVIOCGBIT(EV_ABS, sizeof(absbits)), absbits);
	(void)ioctl(fd, EVIOCGBIT(EV_REL, sizeof(relbits)), relbits);

	DtkDrmInputDevice *dev = &in->devices[in->count];
	memset(dev, 0, sizeof(*dev));
	dev->fd = fd;
	size_t plen = strlen(path);
	if (plen >= sizeof(dev->path))
		plen = sizeof(dev->path) - 1;
	memcpy(dev->path, path, plen);
	dev->path[plen] = '\0';
	dtk_drm_evdev_parser_init(&dev->parser, in->width, in->height);

	gboolean any = FALSE;
	if (evdev_test_bit(evbits, sizeof(evbits) * 8, EV_ABS)) {
		int xcode = -1;
		int ycode = -1;
		/* Prefer the multitouch protocol when the device exposes both:
		 * modern touchscreens report real contacts through MT slots
		 * (tracking IDs + slots) and only keep stale ABS_X/ABS_Y for
		 * compatibility. */
		if (evdev_test_bit(absbits, sizeof(absbits) * 8, ABS_MT_POSITION_X) &&
		    evdev_test_bit(absbits, sizeof(absbits) * 8, ABS_MT_POSITION_Y)) {
			xcode = ABS_MT_POSITION_X;
			ycode = ABS_MT_POSITION_Y;
		} else if (evdev_test_bit(absbits, sizeof(absbits) * 8, ABS_X) &&
			   evdev_test_bit(absbits, sizeof(absbits) * 8, ABS_Y)) {
			xcode = ABS_X;
			ycode = ABS_Y;
		}
		if (xcode >= 0 && ycode >= 0) {
			dev->parser.has_abs = TRUE;
			dev->parser.has_mt = xcode == ABS_MT_POSITION_X;
			dev->parser.abs_x_code = xcode;
			dev->parser.abs_y_code = ycode;
			query_abs_range(fd, xcode, &dev->parser.abs_xmin,
					&dev->parser.abs_xmax);
			query_abs_range(fd, ycode, &dev->parser.abs_ymin,
					&dev->parser.abs_ymax);
			any = TRUE;
		}
	}
	if (evdev_test_bit(evbits, sizeof(evbits) * 8, EV_REL) &&
	    evdev_test_bit(relbits, sizeof(relbits) * 8, REL_X) &&
	    evdev_test_bit(relbits, sizeof(relbits) * 8, REL_Y)) {
		dev->parser.has_rel = TRUE;
		any = TRUE;
	}
	if (evdev_test_bit(evbits, sizeof(evbits) * 8, EV_KEY) &&
	    evdev_test_bit(keybits, sizeof(keybits) * 8, KEY_A) &&
	    evdev_test_bit(keybits, sizeof(keybits) * 8, KEY_SPACE) &&
	    evdev_test_bit(keybits, sizeof(keybits) * 8, KEY_ENTER)) {
		dev->parser.has_keyboard = TRUE;
		any = TRUE;
	}
	if (!any) {
		close(fd);
		return FALSE;
	}
	in->count++;
	return TRUE;
}

static gboolean input_disabled(void)
{
	const char *no_input = getenv("DTK_DRM_NO_INPUT");
	if (no_input && *no_input && strcmp(no_input, "0") != 0)
		return TRUE;
	const char *spec = getenv("DTK_DRM_INPUT_DEVICE");
	if (spec && g_ascii_strcasecmp(spec, "none") == 0)
		return TRUE;
	return FALSE;
}

static void input_open_explicit(DtkDrmInput *in, const char *spec)
{
	gchar *copy = g_strdup(spec);
	if (!copy)
		return;
	gchar **tokens = g_strsplit(copy, ",", -1);
	for (guint i = 0; tokens && tokens[i] && in->count < DTK_DRM_MAX_INPUT_DEVICES; i++) {
		gchar *token = tokens[i];
		while (*token == ' ' || *token == '\t')
			token++;
		size_t len = strlen(token);
		while (len > 0 && (token[len - 1] == ' ' || token[len - 1] == '\t' ||
				   token[len - 1] == '\n'))
			token[--len] = '\0';
		if (*token == '\0' || g_ascii_strcasecmp(token, "none") == 0)
			continue;
		(void)input_open_device(in, token);
	}
	g_strfreev(tokens);
	g_free(copy);
}

static void input_scan_default(DtkDrmInput *in)
{
	DIR *dir = opendir("/dev/input");
	if (!dir)
		return;
	struct dirent *de;
	while ((de = readdir(dir)) && in->count < DTK_DRM_MAX_INPUT_DEVICES) {
		if (strncmp(de->d_name, "event", 5) != 0)
			continue;
		char path[128];
		int n = snprintf(path, sizeof(path), "/dev/input/%s", de->d_name);
		if (n <= 0 || (size_t)n >= sizeof(path))
			continue;
		(void)input_open_device(in, path);
	}
	closedir(dir);
}

DtkDrmInput *dtk_drm_input_new(int width, int height)
{
	DtkDrmInput *input = g_new0(DtkDrmInput, 1);
	input->width = width;
	input->height = height;
	if (input->width < 1)
		input->width = 1;
	if (input->height < 1)
		input->height = 1;
	if (input->width > (int)DTK_DRM_MAX_DIMENSION)
		input->width = (int)DTK_DRM_MAX_DIMENSION;
	if (input->height > (int)DTK_DRM_MAX_DIMENSION)
		input->height = (int)DTK_DRM_MAX_DIMENSION;
	if (input_disabled())
		return input;
	const char *spec = getenv("DTK_DRM_INPUT_DEVICE");
	if (spec && *spec) {
		input_open_explicit(input, spec);
		return input;
	}
	input_scan_default(input);
	return input;
}

void dtk_drm_input_free(DtkDrmInput *input)
{
	if (!input)
		return;
	for (guint i = 0; i < input->count; i++) {
		if (input->devices[i].fd >= 0)
			close(input->devices[i].fd);
		input->devices[i].fd = -1;
	}
	g_free(input);
}

guint dtk_drm_input_get_count(const DtkDrmInput *input)
{
	return input ? input->count : 0;
}

int dtk_drm_input_get_fd(const DtkDrmInput *input, guint index)
{
	if (!input || index >= input->count)
		return -1;
	return input->devices[index].fd;
}

gboolean dtk_drm_input_read_fd(DtkDrmInput *input, int fd, DtkDrmInputEventFunc func,
			       gpointer user_data)
{
	if (!input || fd < 0)
		return FALSE;
	guint index = input->count;
	for (guint i = 0; i < input->count; i++) {
		if (input->devices[i].fd == fd) {
			index = i;
			break;
		}
	}
	if (index >= input->count)
		return FALSE;
	DtkDrmInputDevice *dev = &input->devices[index];
	for (;;) {
		struct input_event ev;
		ssize_t n = read(dev->fd, &ev, sizeof(ev));
		if (n == (ssize_t)sizeof(ev)) {
			DtkDrmEvEvent out[DTK_DRM_EVDEV_MAX_OUT];
			guint n_out = dtk_drm_evdev_parser_feed(&dev->parser, &ev, out,
								G_N_ELEMENTS(out));
			for (guint i = 0; i < n_out; i++) {
				if (func && !func(user_data, &out[i]))
					return TRUE;
			}
			continue;
		}
		if (n < 0 && errno == EINTR)
			continue;
		if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
			return TRUE;
		close(dev->fd);
		dev->fd = -1;
		return FALSE;
	}
}
