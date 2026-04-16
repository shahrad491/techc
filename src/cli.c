#include "cli.h"
#include "types.h"
#include "utils.h"
#include "parser.h"
#include "codegen.h"
#include "devserver.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>
#include <time.h>
#include <sys/types.h>
#include <signal.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <errno.h>

void print_version(void) {
  printf("TechC Compiler %s\n", COMPILER_VERSION);
}

void print_help(void) {
  printf("TechC Compiler %s\n", COMPILER_VERSION);
  printf("Usage: techc <command> [options]\n\n");
  printf("Commands:\n");
  printf("  init <project_name>  Initialize a new TechC project\n");
  printf("                       - Use --yes for noninteractive defaults\n");
  printf("  build                Build the project (creates build/ folder)\n");
  printf("  dev                  Start development server with hot reload\n");
  printf("                       - Watches main.techc for changes\n");
  printf("                       - Auto-rebuilds on file changes\n");
  printf("                       - Serves at http://localhost:4500 (configurable in .env)\n");
  printf("                       - Entry point: main.techc\n");
  printf("  compile <file>       Compile a single .techc file\n\n");
  printf("  doctor               Check local TechC toolchain and project setup\n\n");
  printf("Description:\n");
  printf("  Transforms C-first .techc components into HTML, CSS, JS, and WASM.\n\n");
  printf("Blocks:\n");
  printf("  template { ... }       HTML markup\n");
  printf("  script { ... }         Browser JavaScript glue\n");
  printf("  C is the default       Everything outside imports/template/script is C\n\n");
  printf("Imports:\n");
  printf("  import \"./style.css\"                 CSS import\n");
  printf("  import App from \"./src/app.techc\"    Component import\n\n");
  printf("WASM:\n");
  printf("  C code is compiled to build/app.wasm with clang wasm32.\n");
  printf("  Use #include \"techc.h\" for printf/puts-style helpers.\n\n");
  printf("  Requires: clang with wasm32 target (clang -print-targets | grep wasm)\n\n");
  printf("Options:\n");
  printf("  -h, --help       Show this help message and exit.\n");
  printf("  -v, --version    Show compiler version and exit.\n");
  printf("  -o <file>        Set output file (default: build.html)\n\n");
  printf("Examples:\n");
  printf("  techc init my-app\n");
  printf("  techc init my-app --yes\n");
  printf("  techc build\n");
  printf("  techc dev\n");
  printf("  techc doctor\n");
  printf("  techc compile app.techc -o dist/index.html\n");
}

int is_techc_project(void) {
  return access("info.json", F_OK) == 0 && access("main.techc", F_OK) == 0;
}

static void create_directory(const char *path) {
  if (mkdir(path, 0755) != 0) {
    perror("mkdir");
    exit(1);
  }
}

static void write_file(const char *path, const char *content) {
  FILE *f = fopen(path, "w");
  if (!f) {
    perror("fopen");
    exit(1);
  }
  fprintf(f, "%s", content);
  fclose(f);
}

static const char *fallback_techc_h =
  "#ifndef TECHC_H\n"
  "#define TECHC_H\n"
  "__attribute__((import_module(\"env\"), import_name(\"js_print\")))\n"
  "extern void js_print(const char *str, int len);\n"
  "__attribute__((import_module(\"env\"), import_name(\"js_set_text\")))\n"
  "extern void js_set_text(const char *id, int id_len, const char *text, int text_len);\n"
  "static inline int _mh_strlen(const char *s){int n=0;while(s[n])n++;return n;}\n"
  "static inline void print(const char *s){js_print(s,_mh_strlen(s));}\n"
  "static inline void println(const char *s){print(s);js_print(\"\\n\",1);}\n"
  "static inline void set_text(const char *id,const char *text){js_set_text(id,_mh_strlen(id),text,_mh_strlen(text));}\n"
  "static inline int _techc_int_to_string(int n,char *buf){char tmp[22];int i=21,out=0;tmp[i]='\\0';int neg=n<0;unsigned int u=neg?(unsigned int)(-(n+1))+1u:(unsigned int)n;if(u==0){buf[out++]='0';buf[out]='\\0';return out;}while(u>0){tmp[--i]='0'+(u%10);u/=10;}if(neg)tmp[--i]='-';while(tmp[i])buf[out++]=tmp[i++];buf[out]='\\0';return out;}\n"
  "static inline void set_text_int(const char *id,int value){char buf[22];int len=_techc_int_to_string(value,buf);js_set_text(id,_mh_strlen(id),buf,len);}\n"
  "static inline void print_int(int n){char buf[22];int len=_techc_int_to_string(n,buf);js_print(buf,len);}\n"
  "static inline void printf(const char *fmt,...){__builtin_va_list ap;__builtin_va_start(ap,fmt);const char *p=fmt;while(*p){if(*p!='%'){const char *s=p;while(*p&&*p!='%')p++;js_print(s,(int)(p-s));continue;}p++;if(*p=='d'||*p=='i')print_int(__builtin_va_arg(ap,int));else if(*p=='s'){const char *s=__builtin_va_arg(ap,const char*);if(s)js_print(s,_mh_strlen(s));}else if(*p=='%')js_print(\"%\",1);else{js_print(\"%\",1);js_print(p,1);}p++;}__builtin_va_end(ap);}\n"
  "#define puts(s) println(s)\n"
  "#define signal\n"
  "#endif\n";

static char* get_user_input(const char *prompt, char *buffer, size_t size) {
  printf("%s", prompt);
  fflush(stdout);
  if (fgets(buffer, size, stdin) == NULL) {
    return NULL;
  }
  size_t len = strlen(buffer);
  if (len > 0 && buffer[len-1] == '\n') {
    buffer[len-1] = '\0';
  }
  return buffer;
}

void cmd_init(const char *project_name, int use_defaults) {
  char author[256] = "";
  char description[512] = "";
  char version[64] = "1.0.0";
  
  printf("\n🚀 Initializing TechC project: %s\n\n", project_name);
  
  if (use_defaults) {
    strcpy(author, "TechC Developer");
    snprintf(description, sizeof(description), "A TechC app");
  } else {
    get_user_input("Author name: ", author, sizeof(author));
    get_user_input("Description: ", description, sizeof(description));
    get_user_input("Version (default: 1.0.0): ", version, sizeof(version));
  }
  
  if (strlen(version) == 0) {
    strcpy(version, "1.0.0");
  }
  
  printf("\n📁 Creating project structure...\n");

  char *runtime_header = read_file("src/techc.h");
  
  create_directory(project_name);
  chdir(project_name);
  
  create_directory("src");
  create_directory("public");
  write_file("techc.h", runtime_header ? runtime_header : fallback_techc_h);
  if (runtime_header) {
    free(runtime_header);
  }
  
  char info_json[1024];
  snprintf(info_json, sizeof(info_json),
    "{\n"
    "  \"name\": \"%s\",\n"
    "  \"version\": \"%s\",\n"
    "  \"description\": \"%s\",\n"
    "  \"author\": \"%s\",\n"
    "  \"entry\": \"main.techc\"\n"
    "}\n",
    project_name, version, description, author);
  write_file("info.json", info_json);
  
  const char *main_techc = 
    "import \"./main.css\"\n"
    "import App from \"./src/app.techc\"\n"
    "\n"
    "template {\n"
    "  <div class=\"counter-container\">\n"
    "    <App />\n"
    "  </div>\n"
    "}\n"
    "";
  
  write_file("main.techc", main_techc);
  
  const char *app_techc = 
    "#include \"techc.h\"\n"
    "\n"
    "void update_count();\n"
    "\n"
    "int count = 0;\n"
    "\n"
    "void increment() {\n"
    "  count++;\n"
    "  update_count();\n"
    "}\n"
    "\n"
    "void decrement() {\n"
    "  count--;\n"
    "  update_count();\n"
    "}\n"
    "\n"
    "void reset() {\n"
    "  count = 0;\n"
    "  update_count();\n"
    "}\n"
    "\n"
    "void update_count() {\n"
    "  set_text_int(\"count\", count);\n"
    "}\n"
    "\n"
    "template {\n"
    "  <div>\n"
    "    <h1>Welcome to TechC!</h1>\n"
    "    <div class=\"counter\">\n"
    "      <p>Count: <span id=\"count\">0</span></p>\n"
    "      <button on:click={increment}>Increment</button>\n"
    "      <button on:click={decrement}>Decrement</button>\n"
    "      <button on:click={reset}>Reset</button>\n"
    "    </div>\n"
    "  </div>\n"
    "}\n"
    "\n";
  
  write_file("src/app.techc", app_techc);
  
  const char *main_css = 
    "  * {\n"
    "    margin: 0;\n"
    "    padding: 0;\n"
    "    box-sizing: border-box;\n"
    "  }\n"
    "\n"
    "  body {\n"
    "    font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif;\n"
    "    background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);\n"
    "    min-height: 100vh;\n"
    "    display: flex;\n"
    "    justify-content: center;\n"
    "    align-items: center;\n"
    "  }\n"
    "\n"
    "  .counter-container {\n"
    "    background: white;\n"
    "    padding: 3rem;\n"
    "    border-radius: 20px;\n"
    "    box-shadow: 0 20px 60px rgba(0,0,0,0.3);\n"
    "    text-align: center;\n"
    "  }\n"
    "\n"
    "  h1 {\n"
    "    color: #667eea;\n"
    "    margin-bottom: 2rem;\n"
    "    font-size: 2.5rem;\n"
    "  }\n"
    "\n"
    "  .counter {\n"
    "    margin-top: 2rem;\n"
    "  }\n"
    "\n"
    "  #count {\n"
    "    font-size: 3rem;\n"
    "    font-weight: bold;\n"
    "    color: #764ba2;\n"
    "  }\n"
    "\n"
    "  button {\n"
    "    margin: 1rem 0.5rem;\n"
    "    padding: 0.8rem 2rem;\n"
    "    font-size: 1rem;\n"
    "    border: none;\n"
    "    border-radius: 10px;\n"
    "    background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);\n"
    "    color: white;\n"
    "    cursor: pointer;\n"
    "    transition: transform 0.2s, box-shadow 0.2s;\n"
    "  }\n"
    "\n"
    "  button:hover {\n"
    "    transform: translateY(-2px);\n"
    "    box-shadow: 0 5px 15px rgba(0,0,0,0.2);\n"
    "  }\n"
    "\n"
    "  button:active {\n"
    "    transform: translateY(0);\n"
    "  }\n";
  
  write_file("main.css", main_css);
  
  const char *index_html = 
    "<!DOCTYPE html>\n"
    "<html lang=\"en\">\n"
    "<head>\n"
    "  <meta charset=\"UTF-8\">\n"
    "  <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n"
    "  <title>TechC App</title>\n"
    "  <!-- techc:styles -->\n"
    "</head>\n"
    "<body>\n"
    "  <!-- techc:app -->\n"
    "  <!-- techc:scripts -->\n"
    "</body>\n"
    "</html>\n";
  write_file("public/index.html", index_html);
  
  const char *robots_txt = 
    "User-agent: *\n"
    "Allow: /\n";
  write_file("public/robots.txt", robots_txt);
  
  const char *gitignore = 
    "node_modules/\n"
    "build/\n"
    ".env\n"
    "*.o\n"
    "*.wasm\n"
    ".DS_Store\n";
  write_file(".gitignore", gitignore);
  
  const char *env_example = 
    "# Development server port (default: 4500)\n"
    "DEV_PORT=4500\n";
  write_file(".env.example", env_example);
  
  write_file(".env", "DEV_PORT=4500\n");
  
  printf("\n✅ Project created successfully!\n\n");
  printf("📂 Project structure:\n");
  printf("  %s/\n", project_name);
  printf("  ├── src/\n");
  printf("  │   └── app.techc\n");
  printf("  ├── public/\n");
  printf("  │   ├── index.html\n");
  printf("  │   └── robots.txt\n");
  printf("  ├── main.techc\n");
  printf("  ├── main.css\n");
  printf("  ├── techc.h\n");
  printf("  ├── info.json\n");
  printf("  ├── .gitignore\n");
  printf("  ├── .env\n");
  printf("  └── .env.example\n");
  printf("\n🎯 Next steps:\n");
  printf("  cd %s\n", project_name);
  printf("  techc dev\n\n");
}

void cmd_build(void) {
  if (!is_techc_project()) {
    printf("Error: Not a TechC project. Run 'techc init <name>' first.\n");
    exit(1);
  }
  
  printf("🔨 Building project...\n");
  
  // Ensure build directory exists
  if (access("build", F_OK) != 0) {
    if (mkdir("build", 0755) != 0) {
      perror("Error creating build directory");
      exit(1);
    }
  }
  
  char *source = read_file("main.techc");
  if (!source) {
    printf("Error: Could not read 'main.techc'\n");
    exit(1);
  }
  
  SFCComponent *app = parse_sfc(source, ".");
  if (generate_final_output(app, "build/index.html") != 0) {
    free(source);
    exit(1);
  }
  
  free(source);
  
  if (copy_directory_contents("public", "build", "index.html") != 0) {
    printf("Warning: Some public assets could not be copied.\n");
  }
  
  printf("✅ Build complete! Output: build/index.html\n");
}

static int command_exists(const char *command) {
  char check_cmd[256];
  snprintf(check_cmd, sizeof(check_cmd), "command -v %s >/dev/null 2>&1", command);
  return system(check_cmd) == 0;
}

static int clang_has_wasm_target(void) {
  FILE *pipe = popen("clang -print-targets 2>/dev/null", "r");
  if (!pipe)
    return 0;

  char line[256];
  int found = 0;
  while (fgets(line, sizeof(line), pipe)) {
    if (strstr(line, "wasm32")) {
      found = 1;
      break;
    }
  }

  pclose(pipe);
  return found;
}

static int read_doctor_port(void) {
  int port = 4500;
  FILE *f = fopen(".env", "r");
  if (f) {
    char line[256];
    while (fgets(line, sizeof(line), f)) {
      if (strncmp(line, "DEV_PORT=", 9) == 0) {
        port = atoi(line + 9);
        break;
      }
    }
    fclose(f);
  }
  return port;
}

static int port_is_available(int port) {
  int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0)
    return -1;

  int opt = 1;
  setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

  struct sockaddr_in addr;
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  addr.sin_port = htons(port);

  int ok = bind(fd, (struct sockaddr *)&addr, sizeof(addr)) == 0;
  int saved_errno = errno;
  close(fd);
  if (ok)
    return 1;
  if (saved_errno == EADDRINUSE)
    return 0;
  return -1;
}

void cmd_doctor(void) {
  int ok = 1;

  printf("🩺 TechC doctor\n\n");

  if (command_exists("clang")) {
    printf("✅ clang found\n");
  } else {
    printf("❌ clang not found\n");
    ok = 0;
  }

  if (clang_has_wasm_target()) {
    printf("✅ clang wasm32 target available\n");
  } else {
    printf("❌ clang wasm32 target not available\n");
    ok = 0;
  }

  if (access("src/techc.h", F_OK) == 0 ||
      access("techc.h", F_OK) == 0 ||
      access("/usr/local/share/techc/techc.h", F_OK) == 0) {
    printf("✅ techc.h found\n");
  } else {
    printf("❌ techc.h not found\n");
    ok = 0;
  }

  if (is_techc_project()) {
    printf("✅ TechC project files found\n");
  } else {
    printf("ℹ️  Not inside a TechC project (missing info.json or main.techc)\n");
  }

  int port = read_doctor_port();
  int port_status = port_is_available(port);
  if (port_status > 0) {
    printf("✅ dev port %d available\n", port);
  } else if (port_status == 0) {
    printf("❌ dev port %d is already in use\n", port);
    ok = 0;
  } else {
    printf("ℹ️  dev port %d could not be verified in this environment\n", port);
  }

  printf("\n%s\n", ok ? "Doctor passed." : "Doctor found issues.");
  if (!ok) {
    exit(1);
  }
}

static int dev_server_running = 1;

static void sigint_handler(int sig) {
  (void)sig;
  dev_server_running = 0;
  printf("\n\n🛑 Stopping dev server...\n");
}

static time_t get_file_mtime(const char *path) {
  struct stat st;
  if (stat(path, &st) == 0) {
    return st.st_mtime;
  }
  return 0;
}

static int read_dev_port(void) {
  int port = 4500;
  FILE *f = fopen(".env", "r");
  if (f) {
    char line[256];
    while (fgets(line, sizeof(line), f)) {
      if (strncmp(line, "DEV_PORT=", 9) == 0) {
        port = atoi(line + 9);
        break;
      }
    }
    fclose(f);
  }
  return port;
}

void cmd_dev(void) {
  if (!is_techc_project()) {
    printf("Error: Not a TechC project. Run 'techc init <name>' first.\n");
    exit(1);
  }
  
  int port = read_dev_port();
  
  // Use new implementation
  cmd_dev_new(port);
  return;
}
