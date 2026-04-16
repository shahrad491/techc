#ifndef TECHC_TYPES_H
#define TECHC_TYPES_H

#define COMPILER_VERSION "v0.0.1"

typedef struct ASTNode {
  char *tag;
  char *attributes;
  char *text;
  struct ASTNode **children;
  int child_count;
  int child_capacity;
} ASTNode;

typedef struct ImportedComponent {
  char *name;
  char *template_content;
  char *script_content;
  char *c_code;
  struct ImportedComponent *next;
} ImportedComponent;

typedef struct {
  char *script_content;
  char *style_content;
  char *c_content;
  ASTNode *template_root;
  ImportedComponent *components;
} SFCComponent;

#endif
