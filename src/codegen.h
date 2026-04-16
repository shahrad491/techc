#ifndef MYHTML_CODEGEN_H
#define MYHTML_CODEGEN_H

#include "types.h"
#include <stdio.h>

void generate_html_recursively(ASTNode *node, FILE *out);
int  generate_final_output(SFCComponent *component, const char *output_filename);

void set_dev_mode(int enabled);

#endif
