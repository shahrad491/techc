#ifndef MYHTML_UTILS_H
#define MYHTML_UTILS_H

#include "types.h"

ASTNode *create_node(const char *tag);
void     add_child(ASTNode *parent, ASTNode *child);
char    *read_file(const char *filename);
int      copy_file(const char *source_path, const char *dest_path);
int      copy_directory_contents(const char *source_dir, const char *dest_dir,
                                 const char *skip_name);

#endif
