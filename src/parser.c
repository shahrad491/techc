#include "parser.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ── HTML parser ────────────────────────────────────────────────────────────

ASTNode *parse_html(const char *source, int *index) {
  ASTNode *current_node = create_node("ROOT");
  int len = strlen(source);

  while (*index < len) {
    if (source[*index] == '<') {
      if (source[*index + 1] == '/') {
        // closing tag — skip to '>' and break out of this recursion level
        while (source[*index] != '>' && *index < len)
          (*index)++;
        (*index)++;
        break;
      } else {
        // opening tag
        (*index)++;
        int start = *index;
        while (source[*index] != '>' && source[*index] != ' ' && *index < len)
          (*index)++;

        char tag_name[64] = {0};
        strncpy(tag_name, source + start, *index - start);

        ASTNode *child = create_node(tag_name);

        // attributes
        if (source[*index] == ' ') {
          start = *index + 1;
          while (source[*index] != '>' && *index < len)
            (*index)++;
          child->attributes = strndup(source + start, *index - start);
        }
        (*index)++; // skip '>'

        // recursively parse children
        ASTNode *subtree = parse_html(source, index);
        for (int i = 0; i < subtree->child_count; i++)
          add_child(child, subtree->children[i]);
        if (subtree->text)
          child->text = strdup(subtree->text);

        add_child(current_node, child);
        free(subtree->children);
        free(subtree);
      }
    } else {
      // raw text node
      int start = *index;
      while (source[*index] != '<' && *index < len)
        (*index)++;
      if (*index > start) {
        char *text = strndup(source + start, *index - start);
        if (strlen(text) > 0 && text[0] != '\n') {
          ASTNode *text_node = create_node(NULL);
          text_node->text = text;
          add_child(current_node, text_node);
        } else {
          free(text);
        }
      }
    }
  }
  return current_node;
}

// ── New syntax parser helpers ──────────────────────────────────────────────

static char *resolve_path_alias(const char *path, const char *base_dir) {
  static char resolved[512];

  if (strstr(path, "..")) {
    printf("Error: Unsafe import path rejected: %s\n", path);
    snprintf(resolved, sizeof(resolved), "__TECHC_INVALID_IMPORT__");
    return resolved;
  }
  
  if (path[0] == '@' && path[1] == '/') {
    // @ refers to project root (where main.techc is)
    snprintf(resolved, sizeof(resolved), "%s", path + 2);
  } else if (path[0] == '/') {
    snprintf(resolved, sizeof(resolved), "%s", path);
  } else {
    snprintf(resolved, sizeof(resolved), "%s/%s", base_dir, path);
  }
  
  return resolved;
}

static char *extract_brace_block(const char *source, const char *block_name) {
  char pattern[64];
  snprintf(pattern, sizeof(pattern), "%s {", block_name);
  
  const char *start = strstr(source, pattern);
  if (!start) return NULL;
  
  start = strchr(start, '{');
  if (!start) return NULL;
  
  start++; // skip '{'
  
  // Find matching closing brace
  int brace_count = 1;
  const char *p = start;
  
  while (*p && brace_count > 0) {
    if (*p == '{') brace_count++;
    else if (*p == '}') brace_count--;
    if (brace_count > 0) p++;
  }
  
  if (brace_count != 0) return NULL;
  
  int length = p - start;
  char *content = (char *)malloc(length + 1);
  strncpy(content, start, length);
  content[length] = '\0';
  
  return content;
}

static char *extract_css_import(const char *source, const char *base_dir) {
  // cssImport styles from "@/main.css"
  const char *start = strstr(source, "cssImport");
  if (!start) return NULL;
  
  const char *from = strstr(start, "from");
  if (!from) return NULL;
  
  const char *quote1 = strchr(from, '"');
  if (!quote1) return NULL;
  
  quote1++;
  const char *quote2 = strchr(quote1, '"');
  if (!quote2) return NULL;
  
  int path_len = quote2 - quote1;
  char path[256];
  strncpy(path, quote1, path_len);
  path[path_len] = '\0';
  
  char *resolved = resolve_path_alias(path, base_dir);
  printf(">> Importing CSS from: %s\n", resolved);
  
  char *content = read_file(resolved);
  if (!content) {
    printf("Warning: Could not read CSS file: %s\n", resolved);
    return NULL;
  }
  
  return content;
}

// ── New modular parser ─────────────────────────────────────────────────────

static char *extract_c_code(const char *source) {
  // Extract everything that's NOT in template{} or script{} blocks
  char *result = malloc(strlen(source) + 1);
  if (!result) return NULL;
  
  int result_idx = 0;
  const char *p = source;
  
  while (*p) {
    // Skip import statements
    if (strncmp(p, "import ", 7) == 0) {
      while (*p && *p != '\n') p++;
      if (*p == '\n') p++;
      continue;
    }
    
    // Skip template blocks
    if (strncmp(p, "template {", 10) == 0 || strncmp(p, "template{", 9) == 0) {
      // Find matching closing brace
      int brace_count = 0;
      while (*p) {
        if (*p == '{') brace_count++;
        else if (*p == '}') {
          brace_count--;
          if (brace_count == 0) {
            p++;
            break;
          }
        }
        p++;
      }
      continue;
    }
    
    // Skip script blocks
    if (strncmp(p, "script {", 8) == 0 || strncmp(p, "script{", 7) == 0) {
      // Find matching closing brace
      int brace_count = 0;
      while (*p) {
        if (*p == '{') brace_count++;
        else if (*p == '}') {
          brace_count--;
          if (brace_count == 0) {
            p++;
            break;
          }
        }
        p++;
      }
      continue;
    }
    
    // Copy C code
    result[result_idx++] = *p++;
  }
  
  result[result_idx] = '\0';
  return result;
}

static char *process_imports(const char *source, const char *base_dir, char **css_content) {
  // Process import statements and return combined C code
  char *combined_c = malloc(65536);  // Large buffer for combined code
  if (!combined_c) return NULL;
  combined_c[0] = '\0';
  ImportedComponent *components_head = NULL;
  
  const char *p = source;
  while (*p) {
    if (strncmp(p, "import ", 7) == 0) {
      p += 7;
      
      // Check if it's a CSS import (no "from")
      const char *quote1 = strchr(p, '"');
      if (quote1) {
        const char *from_check = strstr(p, " from ");
        
        if (!from_check || from_check > quote1) {
          // CSS import: import "./main.css"
          quote1++;
          const char *quote2 = strchr(quote1, '"');
          if (quote2) {
            int path_len = quote2 - quote1;
            char path[256];
            strncpy(path, quote1, path_len);
            path[path_len] = '\0';
            
            char *resolved = resolve_path_alias(path, base_dir);
            printf(">> Importing CSS from: %s\n", resolved);
            
            char *css = read_file(resolved);
            if (css) {
              if (*css_content) {
                *css_content = realloc(*css_content, strlen(*css_content) + strlen(css) + 2);
                strcat(*css_content, "\n");
                strcat(*css_content, css);
                free(css);
              } else {
                *css_content = css;
              }
            }
          }
        } else {
          // Component import: import App from "./app.techc"
          // Extract component name
          char comp_name[64];
          int i = 0;
          while (*p && *p != ' ' && i < 63) {
            comp_name[i++] = *p++;
          }
          comp_name[i] = '\0';
          
          // Skip to path
          const char *from_pos = strstr(p, " from ");
          if (from_pos) {
            p = from_pos + 6;
            quote1 = strchr(p, '"');
            if (quote1) {
              quote1++;
              const char *quote2 = strchr(quote1, '"');
              if (quote2) {
                int path_len = quote2 - quote1;
                char path[256];
                strncpy(path, quote1, path_len);
                path[path_len] = '\0';
                
                char *resolved = resolve_path_alias(path, base_dir);
                printf(">> Importing component '%s' from: %s\n", comp_name, resolved);
                
                char *imported_source = read_file(resolved);
                if (imported_source) {
                  // Extract C code from imported file
                  
                  // Store component info for template resolution
                  ImportedComponent *comp = malloc(sizeof(ImportedComponent));
                  comp->name = strdup(comp_name);
                  comp->template_content = extract_brace_block(imported_source, "template");
                  comp->script_content = extract_brace_block(imported_source, "script");
                  comp->c_code = extract_c_code(imported_source);
                  comp->next = components_head;
                  components_head = comp;
                  
                  char *imported_c = extract_c_code(imported_source);
                  if (imported_c) {
                    strcat(combined_c, "\n// Imported from ");
                    strcat(combined_c, path);
                    strcat(combined_c, "\n");
                    strcat(combined_c, imported_c);
                    strcat(combined_c, "\n");
                    free(imported_c);
                  }
                  free(imported_source);
                }
              }
            }
          }
        }
      }
    }
    
    while (*p && *p != '\n') p++;
    if (*p == '\n') p++;
  }
  
  // Add main file's C code
  char *main_c = extract_c_code(source);
  if (main_c) {
    strcat(combined_c, main_c);
    free(main_c);
  }
  
  // Store components in a global or pass them through
  // For now, we'll need to modify the function signature
  
  return combined_c;
}

static char *resolve_component_tags(const char *template_html, ImportedComponent *components) {
  if (!template_html) return NULL;
  
  char *result = malloc(strlen(template_html) * 10);  // Large buffer
  if (!result) return NULL;
  result[0] = '\0';
  
  const char *p = template_html;
  
  while (*p) {
    // Look for component tags like <App />
    if (*p == '<') {
      const char *tag_start = p + 1;
      const char *tag_end = tag_start;
      
      // Get tag name
      while (*tag_end && *tag_end != ' ' && *tag_end != '/' && *tag_end != '>') {
        tag_end++;
      }
      
      int tag_len = tag_end - tag_start;
      char tag_name[64];
      if (tag_len < 64) {
        strncpy(tag_name, tag_start, tag_len);
        tag_name[tag_len] = '\0';
        
        // Check if it's a component (starts with uppercase)
        if (tag_name[0] >= 'A' && tag_name[0] <= 'Z') {
          // Find the component
          ImportedComponent *comp = components;
          while (comp) {
            if (strcmp(comp->name, tag_name) == 0) {
              // Found it! Replace with component's template
              if (comp->template_content) {
                strcat(result, comp->template_content);
              }
              
              // Skip to end of self-closing tag
              while (*p && *p != '>') p++;
              if (*p == '>') p++;
              
              goto next_char;
            }
            comp = comp->next;
          }
        }
      }
    }
    
    // Not a component tag, copy as-is
    int len = strlen(result);
    result[len] = *p;
    result[len + 1] = '\0';
    p++;
    
next_char:
    continue;
  }
  
  return result;
}

// ── SFC block extractor ────────────────────────────────────────────────────

char *extract_block_content(const char *source, const char *block_name, const char *base_dir) {
  char open_tag[50], close_tag[50], import_prefix[50];
  sprintf(open_tag,      "[%s]",         block_name);
  sprintf(close_tag,     "[/%s]",        block_name);
  sprintf(import_prefix, "[%s import=\"", block_name);

  // Try new brace syntax first: block { ... }
  char *brace_content = extract_brace_block(source, block_name);
  if (brace_content) {
    return brace_content;
  }
  
  // Fall back to old bracket syntax for backward compatibility
  
  // import="..." form
  const char *import_start = strstr(source, import_prefix);
  if (import_start) {
    import_start += strlen(import_prefix);
    const char *import_end = strchr(import_start, '"');
    if (import_end) {
      int path_len = import_end - import_start;
      char path[256];
      strncpy(path, import_start, path_len);
      path[path_len] = '\0';

      char resolved[512];
      if (base_dir && path[0] != '/') {
        snprintf(resolved, sizeof(resolved), "%s/%s", base_dir, path);
      } else {
        strncpy(resolved, path, sizeof(resolved));
        resolved[sizeof(resolved) - 1] = '\0';
      }

      printf(">> Importing %s from: %s\n", block_name, resolved);
      return read_file(resolved);
    }
  }

  // inline form
  const char *start = strstr(source, open_tag);
  const char *end   = strstr(source, close_tag);

  if (start && end && start < end) {
    start += strlen(open_tag);
    int length = end - start;
    char *content = (char *)malloc(length + 1);
    strncpy(content, start, length);
    content[length] = '\0';
    return content;
  }
  return NULL;
}

// ── SFC top-level parser ───────────────────────────────────────────────────

SFCComponent *parse_sfc(const char *source, const char *base_dir) {
  SFCComponent *component = (SFCComponent *)malloc(sizeof(SFCComponent));

  component->components = NULL;
  
  // Process imports manually to capture components
  char *css_content = NULL;
  char *combined_c = malloc(65536);
  combined_c[0] = '\0';
  
  const char *p = source;
  while (*p) {
    if (strncmp(p, "import ", 7) == 0) {
      p += 7;
      
      const char *quote1 = strchr(p, '"');
      if (quote1) {
        const char *from_check = strstr(p, " from ");
        
        if (!from_check || from_check > quote1) {
          // CSS import
          quote1++;
          const char *quote2 = strchr(quote1, '"');
          if (quote2) {
            int path_len = quote2 - quote1;
            char path[256];
            strncpy(path, quote1, path_len);
            path[path_len] = '\0';
            
            char *resolved = resolve_path_alias(path, base_dir);
            printf(">> Importing CSS from: %s\n", resolved);
            
            char *css = read_file(resolved);
            if (css) {
              if (css_content) {
                css_content = realloc(css_content, strlen(css_content) + strlen(css) + 2);
                strcat(css_content, "\n");
                strcat(css_content, css);
                free(css);
              } else {
                css_content = css;
              }
            } else {
              printf("Warning: Could not read CSS import: %s\n", resolved);
            }
          }
        } else {
          // Component import
          char comp_name[64];
          int i = 0;
          while (*p && *p != ' ' && i < 63) {
            comp_name[i++] = *p++;
          }
          comp_name[i] = '\0';
          
          const char *from_pos = strstr(p, " from ");
          if (from_pos) {
            p = from_pos + 6;
            quote1 = strchr(p, '"');
            if (quote1) {
              quote1++;
              const char *quote2 = strchr(quote1, '"');
              if (quote2) {
                int path_len = quote2 - quote1;
                char path[256];
                strncpy(path, quote1, path_len);
                path[path_len] = '\0';
                
                char *resolved = resolve_path_alias(path, base_dir);
                printf(">> Importing component '%s' from: %s\n", comp_name, resolved);
                
                char *imported_source = read_file(resolved);
                if (imported_source) {
                  // Store component
                  ImportedComponent *comp = malloc(sizeof(ImportedComponent));
                  comp->name = strdup(comp_name);
                  comp->template_content = extract_brace_block(imported_source, "template");
                  comp->script_content = extract_brace_block(imported_source, "script");
                  comp->c_code = extract_c_code(imported_source);
                  comp->next = component->components;
                  component->components = comp;
                  
                  // Add C code
                  if (comp->c_code) {
                    strcat(combined_c, "\n// Imported from ");
                    strcat(combined_c, path);
                    strcat(combined_c, "\n");
                    strcat(combined_c, comp->c_code);
                    strcat(combined_c, "\n");
                  }
                  
                  free(imported_source);
                } else {
                  printf("Warning: Could not read component import '%s': %s\n", comp_name, resolved);
                }
              }
            }
          }
        }
      }
    }
    
    while (*p && *p != '\n') p++;
    if (*p == '\n') p++;
  }
  
  // Add main file's C code
  char *main_c = extract_c_code(source);
  if (main_c) {
    strcat(combined_c, main_c);
    free(main_c);
  }
  
  component->style_content = css_content;
  component->c_content = combined_c;
  
  // Get main template and resolve component tags
  char *main_template = extract_brace_block(source, "template");
  if (main_template) {
    char *resolved_template = resolve_component_tags(main_template, component->components);
    free(main_template);
    
    if (resolved_template) {
      int index = 0;
      component->template_root = parse_html(resolved_template, &index);
      free(resolved_template);
    } else {
      component->template_root = NULL;
    }
  } else {
    component->template_root = NULL;
  }
  
  // Merge script blocks
  char *merged_scripts = malloc(65536);
  merged_scripts[0] = '\0';
  
  // Add scripts from imported components
  ImportedComponent *comp = component->components;
  while (comp) {
    if (comp->script_content) {
      strcat(merged_scripts, "\n// Script from ");
      strcat(merged_scripts, comp->name);
      strcat(merged_scripts, "\n");
      strcat(merged_scripts, comp->script_content);
      strcat(merged_scripts, "\n");
    }
    comp = comp->next;
  }
  
  // Add main script
  char *main_script = extract_brace_block(source, "script");
  if (main_script) {
    strcat(merged_scripts, main_script);
    free(main_script);
  }
  
  component->script_content = merged_scripts;

  return component;
}
