#ifndef MYHTML_PARSER_H
#define MYHTML_PARSER_H

#include "types.h"

ASTNode      *parse_html(const char *source, int *index);
char         *extract_block_content(const char *source, const char *block_name, const char *base_dir);
SFCComponent *parse_sfc(const char *source, const char *base_dir);

#endif
