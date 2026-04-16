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
    if (node->attributes)
      fprintf(out, " %s", node->attributes);
    fprintf(out, ">");
  }

  if (node->text)
    fprintf(out, "%s", node->text);

  for (int i = 0; i < node->child_count; i++)
    generate_html_recursively(node->children[i], out);

  if (node->tag && strcmp(node->tag, "ROOT") != 0)
    fprintf(out, "</%s>\n", node->tag);
}

// ── base64 encoder ─────────────────────────────────────────────────────────

static const char b64_table[] =
  "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static char *base64_encode(const unsigned char *data, size_t len) {
  size_t out_len = 4 * ((len + 2) / 3) + 1;
  char *out = (char *)malloc(out_len);
  if (!out) return NULL;
  size_t i = 0, j = 0;
  while (i < len) {
    unsigned int a = i < len ? data[i++] : 0;
    unsigned int b = i < len ? data[i++] : 0;
    unsigned int c = i < len ? data[i++] : 0;
    unsigned int triple = (a << 16) | (b << 8) | c;
    out[j++] = b64_table[(triple >> 18) & 0x3F];
    out[j++] = b64_table[(triple >> 12) & 0x3F];
    out[j++] = (i - 1 < len || (i - 1 == len && b)) ? b64_table[(triple >> 6) & 0x3F] : '=';
    out[j++] = (i     < len + 1 && c) ? b64_table[triple & 0x3F] : '=';
  }
  /* recalculate padding properly */
  j = 0;
  i = 0;
  while (i + 3 <= len) {
    unsigned int a = data[i]; unsigned int b = data[i+1]; unsigned int c = data[i+2];
    unsigned int triple = (a << 16) | (b << 8) | c;
    out[j++] = b64_table[(triple >> 18) & 0x3F];
    out[j++] = b64_table[(triple >> 12) & 0x3F];
    out[j++] = b64_table[(triple >>  6) & 0x3F];
    out[j++] = b64_table[ triple        & 0x3F];
    i += 3;
  }
  if (i < len) {
    unsigned int a = data[i];
    unsigned int b = (i + 1 < len) ? data[i + 1] : 0;
    unsigned int triple = (a << 16) | (b << 8);
    out[j++] = b64_table[(triple >> 18) & 0x3F];
    out[j++] = b64_table[(triple >> 12) & 0x3F];
    out[j++] = (i + 1 < len) ? b64_table[(triple >> 6) & 0x3F] : '=';
    out[j++] = '=';
  }
  out[j] = '\0';
  return out;
}

// ── read binary file ───────────────────────────────────────────────────────

static unsigned char *read_binary_file(const char *path, size_t *out_len) {
  FILE *f = fopen(path, "rb");
  if (!f) return NULL;
  fseek(f, 0, SEEK_END);
  long len = ftell(f);
  fseek(f, 0, SEEK_SET);
  unsigned char *buf = (unsigned char *)malloc(len);
  fread(buf, 1, len, f);
  fclose(f);
  *out_len = (size_t)len;
  return buf;
}

// ── find directory containing techc.h ────────────────────────────────────

static const char *find_shim_dir(void) {
  /* directories to search for techc.h */
  static const char *candidates[] = {
    "src",
    "/usr/local/share/techc",
    ".",
    NULL
  };
  for (int i = 0; candidates[i]; i++) {
    char probe[300];
    snprintf(probe, sizeof(probe), "%s/techc.h", candidates[i]);
    if (access(probe, R_OK) == 0)
      return (char *)candidates[i];
  }
  return NULL;
}

static char *find_shim_path(void) {
  const char *dir = find_shim_dir();
  if (!dir) return NULL;
  static char path[300];
  snprintf(path, sizeof(path), "%s/techc.h", dir);
  return path;
}

// ── [C] block → wasm32 compiler ───────────────────────────────────────────
//
// 1. Write C source to /tmp/myhtml_XXXXXX.c
//    If the source doesn't include techc.h, prepend it automatically so
//    printf / puts / print work out of the box.
// 2. clang --target=wasm32 -nostdlib ... → /tmp/myhtml_XXXXXX.wasm
// 3. Base64-encode the .wasm bytes
// 4. Emit a self-contained <div> + inline <script> that:
//      - decodes the base64 back to bytes
//      - instantiates the WebAssembly module with a js_print import
//      - calls myhtml_main() (or main() if exported)
//      - streams output into the visible <div>

static void generate_c_runtime(const char *c_code, FILE *out) {
  /* ── 1. write source to temp file ── */
  char src_path[64];
  snprintf(src_path, sizeof(src_path), "/tmp/myhtml_src_%d.c", getpid());
  int src_fd = open(src_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
  if (src_fd < 0) {
    fprintf(stderr, "Error: could not create temp C file\n");
    return;
  }

  FILE *src_f = fdopen(src_fd, "w");

  /* auto-inject shim if user hasn't included it */
  int has_shim    = (strstr(c_code, "techc.h") != NULL);
  int has_stdio   = (strstr(c_code, "stdio.h")  != NULL);
  int has_include = has_shim || has_stdio;
  char *shim_path = find_shim_path();

  if (!has_include && shim_path) {
    fprintf(src_f, "#include \"%s\"\n", shim_path);
  } else if (!has_include) {
    /* inline the bare minimum so print() at least compiles */
    fprintf(src_f,
      "__attribute__((import_module(\"env\"),import_name(\"js_print\")))\n"
      "extern void js_print(const char *s, int len);\n"
      "static inline int _mh_strlen(const char *s){int n=0;while(s[n])n++;return n;}\n"
      "static inline void print(const char *s){js_print(s,_mh_strlen(s));}\n"
      "static inline void println(const char *s){print(s);js_print(\"\\n\",1);}\n"
    );
  }
  /* if user has #include <stdio.h>, replace it — stdio.h isn't available for wasm32 */
  if (has_stdio && !has_shim) {
    /* rewrite: replace '#include <stdio.h>' with shim include */
    const char *needle = "#include <stdio.h>";
    const char *pos = strstr(c_code, needle);
    if (pos && shim_path) {
      fwrite(c_code, 1, pos - c_code, src_f);
      fprintf(src_f, "#include \"%s\"\n", shim_path);
      fwrite(pos + strlen(needle), 1, strlen(c_code) - (pos - c_code) - strlen(needle), src_f);
    } else {
      fwrite(c_code, 1, strlen(c_code), src_f);
    }
  } else {
    fwrite(c_code, 1, strlen(c_code), src_f);
  }
  fclose(src_f);

  /* ── 2. compile to wasm32 ── */
  char wasm_path[64];
  snprintf(wasm_path, sizeof(wasm_path), "/tmp/myhtml_%d.wasm", getpid());

  const char *shim_dir = find_shim_dir();
  char cmd[512];
  snprintf(cmd, sizeof(cmd),
    "clang --target=wasm32 -nostdlib -O1 "
    "-fno-builtin "
    "%s%s "
    "-Wl,--no-entry,--allow-undefined,--export-all "
    "-o %s %s 2>&1",
    shim_dir ? "-I" : "", shim_dir ? shim_dir : "",
    wasm_path, src_path);

  printf(">> Compiling [C] block to WebAssembly...\n");
  FILE *clang = popen(cmd, "r");
  char clang_out[2048] = {0};
  if (clang) {
    fread(clang_out, 1, sizeof(clang_out) - 1, clang);
    int status = pclose(clang);
    if (status != 0) {
      fprintf(stderr, "clang error:\n%s\n", clang_out);
      unlink(src_path);
      /* Emit a visible error box in the HTML instead of silently failing */
      fprintf(out,
        "\n<!-- [C] block: compilation failed -->\n"
        "<div style=\"background:#3b0000;color:#ff8080;font-family:monospace;"
        "padding:1rem;border-radius:6px;white-space:pre-wrap;margin:1rem 0\">"
        "<strong>[C] Compilation Error:</strong>\n%s</div>\n",
        clang_out);
      return;
    }
  }
  if (clang_out[0])
    printf("   clang: %s\n", clang_out);

  /* ── 3. base64-encode the .wasm ── */
  size_t wasm_len = 0;
  unsigned char *wasm_bytes = read_binary_file(wasm_path, &wasm_len);
  unlink(src_path);
  unlink(wasm_path);

  if (!wasm_bytes) {
    fprintf(stderr, "Error: could not read compiled .wasm file\n");
    return;
  }

  char *b64 = base64_encode(wasm_bytes, wasm_len);
  free(wasm_bytes);

  if (!b64) {
    fprintf(stderr, "Error: base64 encoding failed\n");
    return;
  }

  printf(">> [C] block compiled: %zu bytes → %zu b64 chars\n", wasm_len, strlen(b64));

  /* ── 4. emit HTML + inline JS loader ── */
  fprintf(out,
    "\n<!-- [C] block: compiled to WebAssembly by legacy TechC generator -->\n"
    "<script>\n"
    "(function(){\n"
    "  var b64 = '%s';\n"   /* base64 wasm bytes */
    "  var bin = atob(b64);\n"
    "  var bytes = new Uint8Array(bin.length);\n"
    "  for(var i=0;i<bin.length;i++) bytes[i]=bin.charCodeAt(i);\n"
    "  var out = '';\n"
    "  var wasmMem = null;\n"
    "  var imports = { env: {\n"
    "    js_print: function(ptr,len){\n"
    "      var view = new Uint8Array(wasmMem.buffer);\n"
    "      var s = '';\n"
    "      for(var i=0;i<len;i++) s += String.fromCharCode(view[ptr+i]);\n"
    "      out += s;\n"
    "      var countEl = document.getElementById('count');\n"
    "      if(countEl) countEl.textContent = s;\n"
    "    }\n"
    "  }};\n"
    "  WebAssembly.instantiate(bytes.buffer, imports)\n"
    "    .then(function(r){\n"
    "      var exp = r.instance.exports;\n"
    "      wasmMem = exp.memory;\n"
    "      window.wasmExports = exp;\n"  /* Expose exports globally */
    "      if(typeof exp.myhtml_main==='function') exp.myhtml_main();\n"
    "      else if(typeof exp.main==='function') exp.main();\n"
    "      if(out) console.log('[WASM]', out);\n"
    "      window.dispatchEvent(new Event('wasmReady'));\n"  /* Signal ready */
    "    })\n"
    "    .catch(function(e){\n"
    "      console.error('WebAssembly error:', e);\n"
    "    });\n"
    "})();\n"
    "</script>\n",
    b64
  );

  free(b64);
}

// ── Final HTML emitter ─────────────────────────────────────────────────────

int generate_final_output(SFCComponent *component, const char *output_filename) {
  FILE *out = fopen(output_filename, "w");
  if (!out) {
    printf("Error: Could not create output file.\n");
    return -1;
  }

  fprintf(out, "<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"UTF-8\">\n");

  if (component->style_content)
    fprintf(out, "<style>\n%s\n</style>\n", component->style_content);

  fprintf(out, "</head>\n<body>\n");

  if (component->template_root)
    generate_html_recursively(component->template_root, out);
  
  // Add dev server auto-refresh script
  if (dev_mode) {
    fprintf(out, "\n<script>\n");
    fprintf(out, "// TechC Dev Server - SSE Auto-Refresh\n");
    fprintf(out, "const evtSource = new EventSource('/events');\n");
    fprintf(out, "evtSource.onmessage = function(event) {\n");
    fprintf(out, "  if (event.data === 'reload') {\n");
    fprintf(out, "    console.log('🔄 Reloading...');\n");
    fprintf(out, "    location.reload();\n");
    fprintf(out, "  }\n");
    fprintf(out, "};\n");
    fprintf(out, "</script>\n");
    fprintf(out, "\n<script>\n");
  }

  if (component->c_content)
    generate_c_runtime(component->c_content, out);

  if (component->script_content)
    fprintf(out, "\n<script>\n%s\n</script>\n", component->script_content);

  fprintf(out, "</body>\n</html>\n");
  fclose(out);
  printf(">> Compilation successful! Output saved to: %s\n", output_filename);
  return 0;
}

void set_dev_mode(int enabled) {
  dev_mode = enabled;
}
