#include "utils.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

ASTNode *create_node(const char *tag) {
  ASTNode *node = (ASTNode *)malloc(sizeof(ASTNode));
  node->tag = tag ? strdup(tag) : NULL;
  node->attributes = NULL;
  node->text = NULL;
  node->child_capacity = 4;
  node->child_count = 0;
  node->children = (ASTNode **)malloc(sizeof(ASTNode *) * node->child_capacity);
  return node;
}

void add_child(ASTNode *parent, ASTNode *child) {
  if (parent->child_count >= parent->child_capacity) {
    parent->child_capacity *= 2;
    parent->children = (ASTNode **)realloc(
        parent->children, sizeof(ASTNode *) * parent->child_capacity);
  }
  parent->children[parent->child_count++] = child;
}

char *read_file(const char *filename) {
  FILE *f = fopen(filename, "r");
  if (!f)
    return NULL;
  fseek(f, 0, SEEK_END);
  long length = ftell(f);
  fseek(f, 0, SEEK_SET);
  char *buffer = (char *)malloc(length + 1);
  fread(buffer, 1, length, f);
  buffer[length] = '\0';
  fclose(f);
  return buffer;
}

int copy_file(const char *source_path, const char *dest_path) {
  FILE *source = fopen(source_path, "rb");
  if (!source)
    return -1;

  FILE *dest = fopen(dest_path, "wb");
  if (!dest) {
    fclose(source);
    return -1;
  }

  char buffer[8192];
  size_t bytes_read;
  int result = 0;

  while ((bytes_read = fread(buffer, 1, sizeof(buffer), source)) > 0) {
    if (fwrite(buffer, 1, bytes_read, dest) != bytes_read) {
      result = -1;
      break;
    }
  }

  if (ferror(source))
    result = -1;

  fclose(source);
  fclose(dest);
  return result;
}

static int ensure_directory(const char *path) {
  struct stat st;
  if (stat(path, &st) == 0) {
    return S_ISDIR(st.st_mode) ? 0 : -1;
  }
  return mkdir(path, 0755);
}

int copy_directory_contents(const char *source_dir, const char *dest_dir,
                            const char *skip_name) {
  DIR *dir = opendir(source_dir);
  if (!dir)
    return 0;

  if (ensure_directory(dest_dir) != 0) {
    closedir(dir);
    return -1;
  }

  int result = 0;
  struct dirent *entry;
  while ((entry = readdir(dir)) != NULL) {
    if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
      continue;
    if (skip_name && strcmp(entry->d_name, skip_name) == 0)
      continue;

    char source_path[1024];
    char dest_path[1024];
    snprintf(source_path, sizeof(source_path), "%s/%s", source_dir, entry->d_name);
    snprintf(dest_path, sizeof(dest_path), "%s/%s", dest_dir, entry->d_name);

    struct stat st;
    if (stat(source_path, &st) != 0) {
      result = -1;
      continue;
    }

    if (S_ISDIR(st.st_mode)) {
      if (copy_directory_contents(source_path, dest_path, NULL) != 0)
        result = -1;
    } else if (copy_file(source_path, dest_path) != 0) {
      result = -1;
    }
  }

  closedir(dir);
  return result;
}
