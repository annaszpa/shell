#ifndef _BUILTINS_H_
#define _BUILTINS_H_

#define BUILTIN_ERROR 2

typedef struct {
	char* name;
	int (*fun)(char**); 
} builtin_pair;

extern builtin_pair builtins_table[];
int wbudowane( char *cmd, int (**func)(char **));
int echo(char *argv[]);
int undefined(char *argv[]);
int exitt(char *argv[]);
int lcdd(char *argv[]);
int lkilll(char *argv[]);
int llss(char *argv[]);

#endif /* !_BUILTINS_H_ */
