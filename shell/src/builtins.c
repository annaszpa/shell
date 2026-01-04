#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <dirent.h>
#include <signal.h>
#include <errno.h>
#include <limits.h>

#include "builtins.h"

int echo(char*[]);
int undefined(char *[]);
int exitt(char *[]);
int lcdd(char *[]);
int lkilll(char *[]);
int llss(char *[]);

builtin_pair builtins_table[] = {
    {"exit", &exitt},
    {"lecho", &echo},
    {"lcd", &lcdd},
    {"lkill", &lkilll},
    {"lls", &llss},
    {NULL, NULL}
};
int 
wbudowane(char *cmd, int (**func)(char **)) {
    for (int i = 0; builtins_table[i].name != NULL; i++) {
        if (strcmp(builtins_table[i].name, cmd) == 0) {
            *func = builtins_table[i].fun;
            return 1; 
        }
    }
    return 0; 
}

int
ilosc_argumentow(char *argv[]) {
    int i = 0;
    while (argv[i] != NULL) {
        i++;
    }
    return i;
}

int echo(char *argv[]) {
    int i = 1;
    if (argv[i]) printf("%s", argv[i++]);
    while (argv[i])
        printf(" %s", argv[i++]);

    printf("\n");
    fflush(stdout);
    return 0;
}

int undefined(char *argv[]) {
    fprintf(stderr, "Command %s undefined.\n", argv[0]);
    return BUILTIN_ERROR;
}

int exitt(char *argv[]) {
    if(ilosc_argumentow(argv) > 1) {
        return BUILTIN_ERROR;
    }
    exit(0);
}

int lcdd(char *argv[]) {
    if(ilosc_argumentow(argv) > 2) {
        return BUILTIN_ERROR;
    }
    char *p = NULL;
    if (argv[1] == NULL) {
        p = getenv("HOME");
        if (p == NULL) {
            return BUILTIN_ERROR;
        }
    } else {
        p = argv[1];
    }
    if (chdir(p) != 0) {
        return BUILTIN_ERROR;
    }
    return 0;
}

int lkilll(char *argv[]) {
    int sig = SIGTERM;
    int idx = 1;

    if (argv[1] == NULL) {
        return BUILTIN_ERROR;
    }
    
    if (strncmp(argv[1], "-", 1) == 0) {
        char *endptr;
        errno = 0; 
        long sig_long = strtol(argv[1] + 1, &endptr, 10);
        if (*endptr != '\0' || sig_long <= 0 || errno == ERANGE || sig_long > INT_MAX || sig_long < INT_MIN) {
            return BUILTIN_ERROR;
        }
        sig = (int)sig_long;
        idx++;
    }

    if (argv[idx] == NULL) {
        return BUILTIN_ERROR;
    }

    while (argv[idx] != NULL) {
        char *c;
        errno = 0; 
        pid_t pid = strtol(argv[idx], &c, 10);
        if (errno == ERANGE || *c != '\0' || pid <= 0) {
            return BUILTIN_ERROR;
        }

        if (kill(pid, sig) != 0) {
            return BUILTIN_ERROR;
        }
        idx++;
    }
    return 0;
}

int llss(char *argv[]) {
    if (ilosc_argumentow(argv) > 1) {
        return BUILTIN_ERROR;
    }
    DIR *d;
    struct dirent *e;

    d = opendir(".");
    if (d == NULL) {
        return -1;
    }

    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') {
            continue;
        }

        printf("%s\n", e->d_name);
    }

    fflush(stdout);
    closedir(d);
    return 0;
}
