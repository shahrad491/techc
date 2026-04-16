#include <ctype.h>
#include <stdio.h>
#include <libgen.h>
#include <stdlib.h>
#include <string.h>

#define COMPILER_VERSION "v0.1"

// ==========================================
// 1. ساختار داده‌ها (Data Structures)
// ==========================================

typedef struct ASTNode
{
  char* tag;
  char* attributes;
  char* text;
  struct ASTNode** children;
  int child_count;
  int child_capacity;
} ASTNode;

typedef struct
{
  char* script_content;
  char* style_content;
  ASTNode* template_root;
} SFCComponent;

// ==========================================
// 2. توابع کمکی (Helper Functions)
// ==========================================

ASTNode* create_node(const char* tag)
{
  ASTNode* node = (ASTNode*)malloc(sizeof(ASTNode));
  node->tag = tag ? strdup(tag) : NULL;
  node->attributes = NULL;
  node->text = NULL;
  node->child_capacity = 4;
  node->child_count = 0;
  node->children = (ASTNode**)malloc(sizeof(ASTNode*) * node->child_capacity);
  return node;
}

void add_child(ASTNode* parent, ASTNode* child)
{
  if (parent->child_count >= parent->child_capacity)
  {
    parent->child_capacity *= 2;
    parent->children = (ASTNode**)realloc(
      parent->children, sizeof(ASTNode*) * parent->child_capacity);
  }
  parent->children[parent->child_count++] = child;
}

char* read_file(const char* filename)
{
  FILE* f = fopen(filename, "r");
  if (!f)
    return NULL;
  fseek(f, 0, SEEK_END);
  long length = ftell(f);
  fseek(f, 0, SEEK_SET);
  char* buffer = (char*)malloc(length + 1);
  fread(buffer, 1, length, f);
  buffer[length] = '\0';
  fclose(f);
  return buffer;
}

// ==========================================
// 3. پارسر HTML سطح پایین با پیچیدگی $O(N)$
// ==========================================

ASTNode* parse_html(const char* source, int* index)
{
  ASTNode* current_node = create_node("ROOT");
  int len = strlen(source);

  while (*index < len)
  {
    if (source[*index] == '<')
    {
      if (source[*index + 1] == '/')
      {
        // تگ بسته شد
        while (source[*index] != '>' && *index < len)
          (*index)++;
        (*index)++;
        break;
      }
      else
      {
        // تگ باز شد
        (*index)++;
        int start = *index;
        while (source[*index] != '>' && source[*index] != ' ' && *index < len)
          (*index)++;

        char tag_name[64] = {0};
        strncpy(tag_name, source + start, *index - start);

        ASTNode* child = create_node(tag_name);

        // استخراج ویژگی‌ها (Attributes)
        if (source[*index] == ' ')
        {
          start = *index + 1;
          while (source[*index] != '>' && *index < len)
            (*index)++;
          child->attributes = strndup(source + start, *index - start);
        }
        (*index)++; // رد کردن '>'

        // recursive parsing of children
        ASTNode* subtree = parse_html(source, index);
        for (int i = 0; i < subtree->child_count; i++)
        {
          add_child(child, subtree->children[i]);
        }

        // انتقال متن‌ها
        if (subtree->text)
          child->text = strdup(subtree->text);

        add_child(current_node, child);
        free(subtree->children);
        free(subtree);
      }
    }
    else
    {
      // متن خام
      int start = *index;
      while (source[*index] != '<' && *index < len)
        (*index)++;
      if (*index > start)
      {
        char* text = strndup(source + start, *index - start);
        // حذف فضاهای خالی اضافی (ساده‌سازی)
        if (strlen(text) > 0 && text[0] != '\n')
        {
          ASTNode* text_node = create_node(NULL);
          text_node->text = text;
          add_child(current_node, text_node);
        }
        else
        {
          free(text);
        }
      }
    }
  }
  return current_node;
}

// ==========================================
// 4. پارسر SFC (مدیریت بلوک‌ها و Importها)
// ==========================================

char* extract_block_content(const char* source, const char* block_name, const char* base_dir)
{
  char open_tag[50], close_tag[50], import_prefix[50];
  sprintf(open_tag, "[%s]", block_name);
  sprintf(close_tag, "[/%s]", block_name);
  sprintf(import_prefix, "[%s import=\"", block_name);

  // بررسی Import (استفاده از const char *)
  const char* import_start = strstr(source, import_prefix);
  if (import_start)
  {
    import_start += strlen(import_prefix);
    const char* import_end = strchr(import_start, '"');
    if (import_end)
    {
      int path_len = import_end - import_start;
      char path[256];
      strncpy(path, import_start, path_len);
      path[path_len] = '\0';
      char resolved[512];
      if (base_dir && path[0] != '/')
      {
        snprintf(resolved, sizeof(resolved), "%s/%s", base_dir, path);
      }
      else
      {
        strncpy(resolved, path, sizeof(resolved));
        resolved[sizeof(resolved) - 1] = '\0';
      }
      printf(">> Importing %s from: %s\n", block_name, resolved);
      return read_file(resolved);
    }
  }

  // خواندن Inline (استفاده از const char *)
  const char* start = strstr(source, open_tag);
  const char* end = strstr(source, close_tag);

  if (start && end && start < end)
  {
    start += strlen(open_tag);
    int length = end - start;
    char* content = (char*)malloc(length + 1);
    strncpy(content, start, length);
    content[length] = '\0';
    return content;
  }
  return NULL;
}

SFCComponent* parse_sfc(const char* source, const char* base_dir)
{
  SFCComponent* component = (SFCComponent*)malloc(sizeof(SFCComponent));
  component->script_content = extract_block_content(source, "script", base_dir);
  component->style_content = extract_block_content(source, "style", base_dir);

  char* template_src = extract_block_content(source, "template", base_dir);
  if (template_src)
  {
    int index = 0;
    component->template_root = parse_html(template_src, &index);
    free(template_src);
  }
  else
  {
    component->template_root = NULL;
  }

  return component;
}

// ==========================================
// 5. تولیدکننده کد (Code Generator)
// ==========================================

void generate_html_recursively(ASTNode* node, FILE* out)
{
  if (!node)
    return;

  if (node->tag && strcmp(node->tag, "ROOT") != 0)
  {
    fprintf(out, "<%s", node->tag);
    if (node->attributes)
    {
      fprintf(out, " %s", node->attributes);
    }
    fprintf(out, ">");
  }

  if (node->text)
  {
    fprintf(out, "%s", node->text);
  }

  for (int i = 0; i < node->child_count; i++)
  {
    generate_html_recursively(node->children[i], out);
  }

  if (node->tag && strcmp(node->tag, "ROOT") != 0)
  {
    fprintf(out, "</%s>\n", node->tag);
  }
}

void generate_final_output(SFCComponent* component,
                           const char* output_filename)
{
  FILE* out = fopen(output_filename, "w");
  if (!out)
  {
    printf("Error: Could not create output file.\n");
    return;
  }

  fprintf(out, "<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"UTF-8\">\n");

  if (component->style_content)
  {
    fprintf(out, "<style>\n%s\n</style>\n", component->style_content);
  }

  fprintf(out, "</head>\n<body>\n");

  if (component->template_root)
  {
    generate_html_recursively(component->template_root, out);
  }

  if (component->script_content)
  {
    fprintf(out, "\n<script>\n%s\n</script>\n", component->script_content);
  }

  fprintf(out, "</body>\n</html>\n");
  fclose(out);
  printf(">> Compilation successful! Output saved to: %s\n", output_filename);
}

// ==========================================
// 6. رابط خط فرمان (CLI)
// ==========================================

void print_version() { printf("MyHTML Compiler %s\n", COMPILER_VERSION); }

void print_help()
{
  printf("MyHTML Compiler %s\n", COMPILER_VERSION);
  printf("Usage: myhtml [options] [input_file]\n\n");
  printf("Description:\n");
  printf(
    "  A custom compiler that transforms .myhtml single-file components\n");
  printf("  into standard static .html files.\n\n");
  printf("Options:\n");
  printf("  -h, --help     Show this help message and exit.\n");
  printf("  -v, --version  Show compiler version and exit.\n\n");
  printf("Example:\n");
  printf("  myhtml -v\n");
  printf("  myhtml app.myhtml\n");
}

int main(int argc, char* argv[])
{
  const char* input_file = NULL;
  const char* output_file = "build.html"; // خروجی پیش‌فرض

  // پردازش آرگومان‌های خط فرمان با پیچیدگی $O(K)$ که K
  // تعداد آرگومان‌ها است
  for (int i = 1; i < argc; i++)
  {
    if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0)
    {
      print_help();
      return 0;
    }
    else if (strcmp(argv[i], "-v") == 0 ||
      strcmp(argv[i], "--version") == 0)
    {
      print_version();
      return 0;
    }
    else if (argv[i][0] != '-')
    {
      // اگر آرگومان با '-' شروع نشود، آن را به عنوان فایل ورودی در نظر
      // می‌گیریم
      input_file = argv[i];
    }
    else
    {
      printf("Error: Unknown flag '%s'\n", argv[i]);
      printf("Type 'myhtml -h' for help.\n");
      return 1;
    }
  }

  // اگر فایل ورودی مشخص نشده بود، از فایل
  // پیش‌فرض استفاده کن
  if (!input_file)
  {
    input_file = "index.myhtml";
  }

  // شروع فرآیند کامپایل
  char* source = read_file(input_file);
  if (!source)
  {
    printf("Error: Could not read '%s'. File not found.\n", input_file);
    return 1;
  }

  char input_copy[512];
  strncpy(input_copy, input_file, sizeof(input_copy));
  input_copy[sizeof(input_copy) - 1] = '\0';
  char* base_dir = dirname(input_copy);

  printf(">> Compiling '%s'...\n", input_file);
  SFCComponent* app = parse_sfc(source, base_dir);
  generate_final_output(app, output_file);

  free(source);
  return 0;
}
