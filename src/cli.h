#ifndef TECHC_CLI_H
#define TECHC_CLI_H

void print_version(void);
void print_help(void);
void cmd_init(const char *project_name, int use_defaults);
void cmd_build(void);
void cmd_dev(void);
void cmd_doctor(void);

int is_techc_project(void);
void cmd_dev_new(int port);

#endif
