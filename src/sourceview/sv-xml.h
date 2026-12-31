/* SPDX-License-Identifier: LGPL-2.1-or-later */
#ifndef SV_XML_H
#define SV_XML_H
#include <glib.h>
typedef struct _SvXmlNode SvXmlNode;
struct _SvXmlNode {
	char *name;
	char **attr_names;
	char **attr_values;
	GString *text;
	GPtrArray *children; /* SvXmlNode* */
};
SvXmlNode *sv_xml_parse_file(const char *filename, GError **error);
void sv_xml_node_free(SvXmlNode *node);
const char *sv_xml_attr(SvXmlNode *node, const char *name);
char *sv_xml_text(SvXmlNode *node);
#endif
