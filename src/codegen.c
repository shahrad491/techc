#include "codegen.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>

static int dev_mode = 0;

// ── HTML tree emitter ──────────────────────────────────────────────────────

void generate_html_recursively(ASTNode *node, FILE *out) {
  if (!node)
    return;

  if (node->tag && strcmp(node->tag, "ROOT") != 0) {
    fprintf(out, "<%s", node->tag);
    if (node->attributes) {
      fprintf(out, " ");
      const char *p = node->attributes;
      while (*p) {
        if (strncmp(p, "on:", 3) == 0) {
          const char *event_start = p + 3;
          const char *event_end = event_start;
          while ((*event_end >= 'a' && *event_end <= 'z') ||
                 (*event_end >= 'A' && *event_end <= 'Z') ||
                 (*event_end >= '0' && *event_end <= '9') ||
                 *event_end == '-' || *event_end == '_') {
            event_end++;
          }

          if (*event_end == '=' && event_end[1] == '{') {
            const char *handler_start = event_end + 2;
            const char *handler_end = strchr(handler_start, '}');
            if (handler_end) {
              fprintf(out, "data-techc-on-");
              fwrite(event_start, 1, event_end - event_start, out);
              fprintf(out, "=\"");
              fwrite(handler_start, 1, handler_end - handler_start, out);
              fprintf(out, "\"");
              p = handler_end + 1;
              continue;
            }
          }
        }
        fputc(*p, out);
        p++;
      }
    }
    fprintf(out, ">");
  }

  if (node->text)
    fprintf(out, "%s", node->text);

  for (int i = 0; i < node->child_count; i++)
    generate_html_recursively(node->children[i], out);

  if (node->tag && strcmp(node->tag, "ROOT") != 0)
    fprintf(out, "</%s>\n", node->tag);
}

static void write_app_mount(FILE *out, SFCComponent *component) {
  fprintf(out, "  <div id=\"app\">\n");
  if (component->template_root)
    generate_html_recursively(component->template_root, out);
  fprintf(out, "  </div>\n");
}

static void write_styles_tag(FILE *out) {
  fprintf(out, "  <link rel=\"stylesheet\" href=\"styles.css\">\n");
}

static void write_script_tag(FILE *out) {
  fprintf(out, "  <script src=\"app.js\"></script>\n");
}

static int starts_with(const char *text, const char *prefix) {
  return strncmp(text, prefix, strlen(prefix)) == 0;
}

static int write_html_with_placeholders(FILE *out, const char *template_html,
                                        SFCComponent *component) {
  const char *app_token = "<!-- techc:app -->";
  const char *styles_token = "<!-- techc:styles -->";
  const char *scripts_token = "<!-- techc:scripts -->";
  int has_placeholder = strstr(template_html, app_token) ||
                        strstr(template_html, styles_token) ||
                        strstr(template_html, scripts_token);

  if (!has_placeholder)
    return 0;

  const char *p = template_html;
  while (*p) {
    if (starts_with(p, app_token)) {
      write_app_mount(out, component);
      p += strlen(app_token);
    } else if (starts_with(p, styles_token)) {
      write_styles_tag(out);
      p += strlen(styles_token);
    } else if (starts_with(p, scripts_token)) {
      write_script_tag(out);
      p += strlen(scripts_token);
    } else {
      fputc(*p, out);
      p++;
    }
  }

  return 1;
}

static int write_html_with_automatic_injection(FILE *out, const char *template_html,
                                               SFCComponent *component) {
  const char *head_end = strstr(template_html, "</head>");
  const char *body_end = strstr(template_html, "</body>");

  if (!head_end || !body_end)
    return 0;

  fwrite(template_html, 1, head_end - template_html, out);
  write_styles_tag(out);
  fwrite(head_end, 1, body_end - head_end, out);
  write_app_mount(out, component);
  write_script_tag(out);
  fwrite(body_end, 1, strlen(body_end), out);
  return 1;
}

static void write_default_html(FILE *out, SFCComponent *component) {
  fprintf(out, "<!DOCTYPE html>\n");
  fprintf(out, "<html lang=\"en\">\n");
  fprintf(out, "<head>\n");
  fprintf(out, "  <meta charset=\"UTF-8\">\n");
  fprintf(out, "  <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n");
  fprintf(out, "  <title>TechC App</title>\n");
  write_styles_tag(out);
  fprintf(out, "</head>\n");
  fprintf(out, "<body>\n");
  write_app_mount(out, component);
  write_script_tag(out);
  fprintf(out, "</body>\n");
  fprintf(out, "</html>\n");
}

// ── Compile C to WASM file ─────────────────────────────────────────────────

static int compile_c_to_wasm(const char *c_code, const char *output_path) {
  // Write C source to temp file
  char src_path[256];
  snprintf(src_path, sizeof(src_path), "/tmp/techc_src_%d.c", getpid());
  
  FILE *src_f = fopen(src_path, "w");
  if (!src_f) {
    fprintf(stderr, "Error: could not create temp C file\n");
    return -1;
  }
  
  // Auto-inject techc.h if not included
  int has_include = (strstr(c_code, "techc.h") != NULL);
  if (!has_include) {
    fprintf(src_f, "#include \"techc.h\"\n");
  }
  
  fprintf(src_f, "%s", c_code);
  fclose(src_f);
  
  // Find techc.h
  const char *include_paths[] = {
    "src",
    ".",
    "/usr/local/share/techc",
    NULL
  };
  
  char include_flags[512] = "";
  for (int i = 0; include_paths[i]; i++) {
    char flag[128];
    snprintf(flag, sizeof(flag), "-I%s ", include_paths[i]);
    strcat(include_flags, flag);
  }
  
  // Compile to WASM
  char cmd[1024];
  const char *opt_flag = dev_mode ? "-O0" : "-O2";
  snprintf(cmd, sizeof(cmd),
    "clang --target=wasm32 -nostdlib %s -fno-builtin %s"
    "-Wl,--no-entry,--allow-undefined,--export-all "
    "-o %s %s 2>&1",
    opt_flag, include_flags, output_path, src_path);
  
  printf(">> Compiling C to WebAssembly...\n");
  FILE *clang = popen(cmd, "r");
  char clang_out[2048] = {0};
  if (clang) {
    fread(clang_out, 1, sizeof(clang_out) - 1, clang);
    int status = pclose(clang);
    if (status != 0) {
      fprintf(stderr, "Compilation error:\n%s\n", clang_out);
      unlink(src_path);
      return -1;
    }
  }
  
  unlink(src_path);
  
  struct stat st;
  if (stat(output_path, &st) == 0) {
    printf(">> WASM compiled: %ld bytes\n", st.st_size);
    return 0;
  }
  
  return -1;
}

// ── Generate final output ──────────────────────────────────────────────────

int generate_final_output(SFCComponent *component, const char *output_filename) {
  // Extract directory from output filename
  char build_dir[512];
  strncpy(build_dir, output_filename, sizeof(build_dir));
  char *last_slash = strrchr(build_dir, '/');
  if (last_slash) {
    *last_slash = '\0';
  } else {
    strcpy(build_dir, ".");
  }
  
  // 1. Compile C code to WASM file
  if (component->c_content && strlen(component->c_content) > 0) {
    char wasm_path[512];
    snprintf(wasm_path, sizeof(wasm_path), "%s/app.wasm", build_dir);
    
    if (compile_c_to_wasm(component->c_content, wasm_path) != 0) {
      fprintf(stderr, "Error: WASM compilation failed\n");
      return -1;
    }
  }
  
  // 2. Write CSS to file
  if (component->style_content && strlen(component->style_content) > 0) {
    char css_path[512];
    snprintf(css_path, sizeof(css_path), "%s/styles.css", build_dir);
    
    FILE *css_f = fopen(css_path, "w");
    if (css_f) {
      fprintf(css_f, "%s", component->style_content);
      fclose(css_f);
      printf(">> CSS written: %s\n", css_path);
    }
  }
  
  // 3. Write JavaScript to file
  char js_path[512];
  snprintf(js_path, sizeof(js_path), "%s/app.js", build_dir);
  
  FILE *js_f = fopen(js_path, "w");
  if (js_f) {
    // WASM loader
    fprintf(js_f, "// TechC WASM Loader\n");
    fprintf(js_f, "window.TechC = window.TechC || {};\n");
    fprintf(js_f, "window.TechC.setText = (id, text) => {\n");
    fprintf(js_f, "  const el = document.getElementById(id);\n");
    fprintf(js_f, "  if (el) el.textContent = text;\n");
    fprintf(js_f, "};\n");
    fprintf(js_f, "window.TechC.onPrint = window.TechC.onPrint || ((text) => {\n");
    fprintf(js_f, "  const count = document.getElementById('count');\n");
    fprintf(js_f, "  if (count) count.textContent = text;\n");
    fprintf(js_f, "});\n");
    fprintf(js_f, "window.TechC.showError = (title, error) => {\n");
    fprintf(js_f, "  console.error(`[TechC] ${title}:`, error);\n");
    fprintf(js_f, "  let overlay = document.getElementById('techc-error-overlay');\n");
    fprintf(js_f, "  if (!overlay) {\n");
    fprintf(js_f, "    overlay = document.createElement('pre');\n");
    fprintf(js_f, "    overlay.id = 'techc-error-overlay';\n");
    fprintf(js_f, "    overlay.style.cssText = 'position:fixed;left:1rem;right:1rem;bottom:1rem;z-index:99999;background:#3b0000;color:#ffb4b4;padding:1rem;border-radius:8px;white-space:pre-wrap;font:14px monospace;box-shadow:0 8px 30px rgba(0,0,0,.35)';\n");
    fprintf(js_f, "    document.body.appendChild(overlay);\n");
    fprintf(js_f, "  }\n");
    fprintf(js_f, "  overlay.textContent = `[TechC] ${title}\\n${error && error.stack ? error.stack : error}`;\n");
    fprintf(js_f, "};\n");
    fprintf(js_f, "window.TechC.bindEvents = () => {\n");
    fprintf(js_f, "  document.querySelectorAll('*').forEach((el) => {\n");
    fprintf(js_f, "    Array.from(el.attributes).forEach((attr) => {\n");
    fprintf(js_f, "      if (!attr.name.startsWith('data-techc-on-')) return;\n");
    fprintf(js_f, "      const eventName = attr.name.slice('data-techc-on-'.length);\n");
    fprintf(js_f, "      const handlerName = attr.value;\n");
      fprintf(js_f, "      const handler = wasmExports && wasmExports[handlerName];\n");
      fprintf(js_f, "      if (typeof handler !== 'function') {\n");
      fprintf(js_f, "        window.TechC.showError('Missing WASM handler', handlerName);\n");
      fprintf(js_f, "        return;\n");
    fprintf(js_f, "      }\n");
    fprintf(js_f, "      el.addEventListener(eventName, () => handler());\n");
    fprintf(js_f, "    });\n");
    fprintf(js_f, "  });\n");
    fprintf(js_f, "};\n");
    fprintf(js_f, "let wasmExports = null;\n\n");
    fprintf(js_f, "async function initWasm() {\n");
    fprintf(js_f, "  try {\n");
    fprintf(js_f, "    const response = await fetch('app.wasm');\n");
    fprintf(js_f, "    const wasmModule = await WebAssembly.instantiate(\n");
    fprintf(js_f, "      await response.arrayBuffer(),\n");
    fprintf(js_f, "      {\n");
    fprintf(js_f, "        env: {\n");
    fprintf(js_f, "          js_print: (ptr, len) => {\n");
    fprintf(js_f, "            const mem = new Uint8Array(wasmModule.instance.exports.memory.buffer);\n");
    fprintf(js_f, "            const text = new TextDecoder().decode(mem.subarray(ptr, ptr + len));\n");
    fprintf(js_f, "            console.log('[WASM]', text);\n");
    fprintf(js_f, "            window.TechC.onPrint(text);\n");
    fprintf(js_f, "          },\n");
    fprintf(js_f, "          js_set_text: (idPtr, idLen, textPtr, textLen) => {\n");
    fprintf(js_f, "            const mem = new Uint8Array(wasmModule.instance.exports.memory.buffer);\n");
    fprintf(js_f, "            const id = new TextDecoder().decode(mem.subarray(idPtr, idPtr + idLen));\n");
    fprintf(js_f, "            const text = new TextDecoder().decode(mem.subarray(textPtr, textPtr + textLen));\n");
    fprintf(js_f, "            window.TechC.setText(id, text);\n");
    fprintf(js_f, "          }\n");
    fprintf(js_f, "        }\n");
    fprintf(js_f, "      }\n");
    fprintf(js_f, "    );\n");
    fprintf(js_f, "    wasmExports = wasmModule.instance.exports;\n");
    fprintf(js_f, "    window.wasmExports = wasmExports;\n");
    fprintf(js_f, "    window.TechC.bindEvents();\n");
    fprintf(js_f, "    window.dispatchEvent(new Event('wasmReady'));\n");
    fprintf(js_f, "    console.log('✅ WASM loaded');\n");
    fprintf(js_f, "  } catch(e) {\n");
    fprintf(js_f, "    window.TechC.showError('WASM load error', e);\n");
    fprintf(js_f, "  }\n");
    fprintf(js_f, "}\n\n");
    
    // User script
    if (component->script_content && strlen(component->script_content) > 0) {
      fprintf(js_f, "// User Scripts\n");
      fprintf(js_f, "%s\n", component->script_content);
    }
    
    // Auto-init
    fprintf(js_f, "\n// Auto-initialize\n");
    fprintf(js_f, "window.addEventListener('DOMContentLoaded', initWasm);\n");
    
    // Dev mode auto-refresh
    if (dev_mode) {
      fprintf(js_f, "\n// Dev Server Auto-Refresh\n");
      fprintf(js_f, "let techcReloadVersion = null;\n");
      fprintf(js_f, "async function techcCheckReload() {\n");
      fprintf(js_f, "  try {\n");
      fprintf(js_f, "    const response = await fetch('/.techc-version', { cache: 'no-store' });\n");
      fprintf(js_f, "    if (!response.ok) return;\n");
      fprintf(js_f, "    const version = (await response.text()).trim();\n");
      fprintf(js_f, "    if (techcReloadVersion && version && version !== techcReloadVersion) {\n");
      fprintf(js_f, "      console.log('🔄 Reloading...');\n");
      fprintf(js_f, "      location.reload();\n");
      fprintf(js_f, "    }\n");
      fprintf(js_f, "    techcReloadVersion = version;\n");
      fprintf(js_f, "  } catch (e) {}\n");
      fprintf(js_f, "}\n");
      fprintf(js_f, "window.addEventListener('DOMContentLoaded', () => {\n");
      fprintf(js_f, "  techcCheckReload();\n");
      fprintf(js_f, "  setInterval(techcCheckReload, 500);\n");
      fprintf(js_f, "});\n");
    }
    
    fclose(js_f);
    printf(">> JavaScript written: %s\n", js_path);
  }
  
  // 4. Generate HTML from template
  FILE *out = fopen(output_filename, "w");
  if (!out) {
    printf("Error: Could not create output file.\n");
    return -1;
  }
  
  // Try to read public/index.html as a shell template.
  char *template_html = read_file("public/index.html");
  
  if (template_html) {
    if (!write_html_with_placeholders(out, template_html, component) &&
        !write_html_with_automatic_injection(out, template_html, component)) {
      write_default_html(out, component);
    }
    free(template_html);
  } else {
    write_default_html(out, component);
  }
  
  fclose(out);
  printf(">> Compilation successful! Output saved to: %s\n", output_filename);
  return 0;
}

void set_dev_mode(int enabled) {
  dev_mode = enabled;
}
