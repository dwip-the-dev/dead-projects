#ifndef INTERPRETER_H
#define INTERPRETER_H

#define MAX_ARRAY 256

typedef enum {
    TYPE_NUM,
    TYPE_STR,
    TYPE_ARR
} VarType;

typedef struct {
    VarType type;
    double num;
    char str[256];


    int arr_count;
    VarType arr_type[MAX_ARRAY];
    double arr_num[MAX_ARRAY];
    char arr_str[MAX_ARRAY][256];

} VarValue;

typedef struct {
    char name[64];
    int scope;
    VarValue value;
} Var;

typedef struct {
    char name[64];
    char args[8][64];
    int argc;
    int start;
    int end;
    char *code[512];
} Function;

void run_goofy_file(char *path);

#endif
