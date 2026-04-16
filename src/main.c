#include "cli.h"
#include "codegen.h"
#include "parser.h"
#include "utils.h"
#include <libgen.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char *argv[]) {
  const char *input_file  = NULL;
  const char *output_file = "build.html";

  if (argc < 2) {
    print_help();
    return 1;
  }
  
  const char *command = argv[1];
  
  if (strcmp(command, "-h") == 0 || strcmp(command, "--help") == 0) {
    print_help();
    return 0;
  }
  
  if (strcmp(command, "-v") == 0 || strcmp(command, "--version") == 0) {
    print_version();
    return 0;
  }
  
  if (strcmp(command, "init") == 0) {
    if (argc < 3) {
      printf("Error: Project name required.\n");
      printf("Usage: techc init <project_name> [--yes]\n");
      return 1;
    }
    int use_defaults = 0;
    for (int i = 3; i < argc; i++) {
      if (strcmp(argv[i], "--yes") == 0 || strcmp(argv[i], "-y") == 0) {
        use_defaults = 1;
      } else {
        printf("Error: Unknown init option '%s'\n", argv[i]);
        return 1;
      }
    }
    cmd_init(argv[2], use_defaults);
    return 0;
  }
  
  if (strcmp(command, "build") == 0) {
    cmd_build();
    return 0;
  }
  
  if (strcmp(command, "dev") == 0) {
    cmd_dev();
    return 0;
  }

  if (strcmp(command, "doctor") == 0) {
    cmd_doctor();
    return 0;
  }
  
  if (strcmp(command, "compile") == 0) {
    for (int i = 2; i < argc; i++) {
      if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
        output_file = argv[++i];
      } else if (argv[i][0] != '-') {
        input_file = argv[i];
      } else {
        printf("Error: Unknown flag '%s'\n", argv[i]);
        printf("Type 'techc --help' for help.\n");
        return 1;
      }
    }

    if (!input_file) {
      printf("Error: Input file required for compile command.\n");
      printf("Usage: techc compile <file.techc> [-o output.html]\n");
      return 1;
    }

    char *source = read_file(input_file);
    if (!source) {
      printf("Error: Could not read '%s'. File not found.\n", input_file);
      return 1;
    }

    char input_copy[512];
    strncpy(input_copy, input_file, sizeof(input_copy));
    input_copy[sizeof(input_copy) - 1] = '\0';
    char *base_dir = dirname(input_copy);

    printf(">> Compiling '%s'...\n", input_file);
    SFCComponent *app = parse_sfc(source, base_dir);
    if (generate_final_output(app, output_file) != 0) {
      free(source);
      return 1;
    }

    free(source);
    return 0;
  }
  
  printf("Error: Unknown command '%s'\n", command);
  printf("Type 'techc --help' for help.\n");
  return 1;
}
