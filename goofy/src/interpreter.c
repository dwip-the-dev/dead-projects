#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "lexer.h"
#include "util.h"
#include "interpreter.h"

Var vars[512];
int var_count = 0;

Function funcs[128];
int func_count = 0;

int return_flag = 0;
double return_value = 0;

Var* find_var(char *name) {
    for (int i = var_count - 1; i >= 0; i--) {
        if (strcmp(vars[i].name, name) == 0)
            return &vars[i];
    }
    return NULL;
}

void set_num(char *name, double num, int scope) {
    Var *v = find_var(name);
    if (!v) {
        v = &vars[var_count++];
        strcpy(v->name, name);
        v->scope = scope;
    }
    v->value.type = TYPE_NUM;
    v->value.num = num;
}

void set_str(char *name, char *str, int scope) {
    Var *v = find_var(name);
    if (!v) {
        v = &vars[var_count++];
        strcpy(v->name, name);
        v->scope = scope;
    }
    v->value.type = TYPE_STR;
    strcpy(v->value.str, str);
}

void set_array(char *name, VarValue arr, int scope) {
    Var *v = find_var(name);
    if (!v) {
        v = &vars[var_count++];
        strcpy(v->name, name);
        v->scope = scope;
    }
    v->value = arr;
}


double get_num(char *token) {
    Var *v = find_var(token);
    if (v && v->value.type == TYPE_NUM)
        return v->value.num;

    return atof(token);
}

double eval_expr(char *expr) {
    double a, b;
    char left[64], right[64], op;

    if (sscanf(expr, "%s %c %s", left, &op, right) == 3) {
        a = get_num(left);
        b = get_num(right);

        if (op == '+') return a + b;
        if (op == '-') return a - b;
        if (op == '*') return a * b;
        if (op == '/') return a / b;
    }

    return get_num(expr);
}

VarValue parse_array(char *content) {
    VarValue arr;
    arr.type = TYPE_ARR;
    arr.arr_count = 0;

    char *p = content + 1; // skip '['

    while (*p && *p != ']') {

        while (*p == ' ' || *p == ',') p++;

        if (*p == '"') {
            p++;
            char temp[256];
            int idx = 0;

            while (*p && *p != '"')
                temp[idx++] = *p++;

            temp[idx] = 0;
            arr.arr_type[arr.arr_count] = TYPE_STR;
            strcpy(arr.arr_str[arr.arr_count], temp);
            arr.arr_count++;
            p++;
        }
        else {
            char numbuf[64];
            int idx = 0;

            while (*p && *p != ',' && *p != ']' && *p != ' ')
                numbuf[idx++] = *p++;

            numbuf[idx] = 0;

            arr.arr_type[arr.arr_count] = TYPE_NUM;
            arr.arr_num[arr.arr_count] = atof(numbuf);
            arr.arr_count++;
        }
    }

    return arr;
}


void print_value(VarValue *v) {
    if (v->type == TYPE_NUM) {
        printf("%g\n", v->num);
    }
    else if (v->type == TYPE_STR) {
        printf("%s\n", v->str);
    }
    else if (v->type == TYPE_ARR) {
        printf("[");
        for (int i = 0; i < v->arr_count; i++) {

            if (v->arr_type[i] == TYPE_NUM)
                printf("%g", v->arr_num[i]);
            else
                printf("\"%s\"", v->arr_str[i]);

            if (i != v->arr_count - 1) printf(", ");
        }
        printf("]\n");
    }
}

void run_goofy_line_local(char *line, int scope);

void run_goofy_line(char *line) {
    run_goofy_line_local(line, 0);
}

void run_goofy_line_local(char *line, int scope) {

    line = trim(line);

    if (line[0] == '@') return;


    if (strncmp(line, "give", 4) == 0) {
        char expr[256];
        sscanf(line, "give %[^\n]", expr);
        return_value = eval_expr(expr);
        return_flag = 1;
        return;
    }


    if (strncmp(line, "say", 3) == 0) {

        if (line[4] == '"') {
            char msg[256];
            sscanf(line, "say \"%[^\"]\"", msg);
            printf("%s\n", msg);
            return;
        }


        if (strstr(line, "[")) {
            char arrname[64], idxstr[16];
            sscanf(line, "say %[^[][%[^]]]", arrname, idxstr);

            int idx = atoi(idxstr) - 1;

            Var *v = find_var(arrname);
            if (!v || v->value.type != TYPE_ARR) {
                printf("undefined\n");
                return;
            }

            if (idx < 0 || idx >= v->value.arr_count) {
                printf("undefined\n");
                return;
            }

            if (v->value.arr_type[idx] == TYPE_NUM)
                printf("%g\n", v->value.arr_num[idx]);
            else
                printf("%s\n", v->value.arr_str[idx]);

            return;
        }


        char rest[256];
        sscanf(line, "say %[^\n]", rest);
        

        Var *v = find_var(rest);
        if (v) {
            print_value(&v->value);
            return;
        }
        

        char funcname[64];
        int pos = 0;
        if (sscanf(rest, "%s%n", funcname, &pos) == 1) {
            int fidx = -1;
            for (int f = 0; f < func_count; f++) {
                if (strcmp(funcname, funcs[f].name) == 0) {
                    fidx = f;
                    break;
                }
            }
            if (fidx != -1) {
 
                char argsbuf[256];
                strcpy(argsbuf, rest + pos);
                trim(argsbuf);

                char parsed[8][256];
                int argc = 0;
                int i = 0;

                while (argsbuf[i] && argc < 8) {
                    if (argsbuf[i] == '"') {
                        i++;
                        int idx = 0;
                        while (argsbuf[i] && argsbuf[i] != '"')
                            parsed[argc][idx++] = argsbuf[i++];
                        parsed[argc][idx] = 0;
                        argc++;
                        if (argsbuf[i] == '"') i++;
                    }
                    else if (!isspace(argsbuf[i])) {
                        int idx = 0;
                        while (argsbuf[i] && !isspace(argsbuf[i]))
                            parsed[argc][idx++] = argsbuf[i++];
                        parsed[argc][idx] = 0;
                        argc++;
                    }
                    else i++;
                }


                for (int k = 0; k < funcs[fidx].argc && k < argc; k++) {
                    char *arg = trim(parsed[k]);
                    int isnum = 1;
                    int digit_count = 0;

                    for (int c = 0; arg[c]; c++) {
                        if (isdigit(arg[c])) digit_count++;
                        else if (arg[c] == '.' || arg[c] == '-' || arg[c] == '+')
                            continue;
                        else {
                            isnum = 0;
                            break;
                        }
                    }

                    if (isnum && digit_count > 0)
                        set_num(funcs[fidx].args[k], atof(arg), scope + 1);
                    else
                        set_str(funcs[fidx].args[k], arg, scope + 1);
                }


                return_flag = 0;
                return_value = 0;
                
                for (int j = 0; j < funcs[fidx].end - funcs[fidx].start; j++) {
                    run_goofy_line_local(funcs[fidx].code[j], scope + 1);
                    if (return_flag) break;
                }

                printf("%g\n", return_value);
                return;
            }
        }
        

        printf("%g\n", eval_expr(rest));
        return;
    }


    if (strncmp(line, "ask", 3) == 0) {
        char prompt[256], name[64];
        sscanf(line, "ask \"%[^\"]\" -> %s", prompt, name);

        printf("%s", prompt);
        char buf[256];
        fgets(buf, 256, stdin);
        buf[strcspn(buf, "\n")] = 0;

        set_str(name, buf, scope);
        return;
    }


    if (strncmp(line, "yeet", 4) == 0 && strstr(line, "[")) {

        char name[64], arrcontent[256];
        sscanf(line, "yeet %s = %[^\n]", name, arrcontent);

        char *p = trim(arrcontent);

        if (p[0] == '[') {
            VarValue arr = parse_array(p);
            set_array(name, arr, scope);
            return;
        }
    }


    if (strncmp(line, "yeet", 4) == 0) {
        char name[64], expr[256];
        sscanf(line, "yeet %s = %[^\n]", name, expr);

        if (expr[0] == '"' && expr[strlen(expr)-1] == '"') {
            char txt[256];
            sscanf(expr, "\"%[^\"]\"", txt);
            set_str(name, txt, scope);
        }
        else {
            set_num(name, eval_expr(expr), scope);
        }
        return;
    }


    if (strstr(line, "[") && strstr(line, "]") && strstr(line, "=")) {
        char arrname[64], idxstr[16], expr[256];
        sscanf(line, "%[^[][%[^]]] = %[^\n]", arrname, idxstr, expr);

        int idx = atoi(idxstr) - 1;

        Var *v = find_var(arrname);
        if (!v || v->value.type != TYPE_ARR) return;

        if (expr[0] == '"' && expr[strlen(expr)-1] == '"') {
            char temp[256];
            sscanf(expr, "\"%[^\"]\"", temp);

            v->value.arr_type[idx] = TYPE_STR;
            strcpy(v->value.arr_str[idx], temp);
        }
        else {
            v->value.arr_type[idx] = TYPE_NUM;
            v->value.arr_num[idx] = eval_expr(expr);
        }

        return;
    }


    if (strstr(line, "=")) {
        char name[64], expr[256];
        sscanf(line, "%s = %[^\n]", name, expr);

        set_num(name, eval_expr(expr), scope);
        return;
    }

    {
        char funcname[64];
        int pos = 0;

        if (sscanf(line, "%s%n", funcname, &pos) != 1)
            goto skip_call;

        int fidx = -1;
        for (int f = 0; f < func_count; f++) {
            if (strcmp(funcname, funcs[f].name) == 0) {
                fidx = f;
                break;
            }
        }

        if (fidx == -1)
            goto skip_call;

        char argsbuf[256];
        strcpy(argsbuf, line + pos);
        trim(argsbuf);

        char parsed[8][256];
        int argc = 0;

        int i = 0;
        while (argsbuf[i]) {

            if (argsbuf[i] == '"') {
                i++;
                int idx = 0;

                while (argsbuf[i] && argsbuf[i] != '"')
                    parsed[argc][idx++] = argsbuf[i++];

                parsed[argc][idx] = 0;

                argc++;
                if (argsbuf[i] == '"') i++;
            }
            else if (!isspace(argsbuf[i])) {
                int idx = 0;
                while (argsbuf[i] && !isspace(argsbuf[i]))
                    parsed[argc][idx++] = argsbuf[i++];

                parsed[argc][idx] = 0;
                argc++;
            }
            else i++;
        }

        for (int k = 0; k < funcs[fidx].argc; k++) {

            char *arg = trim(parsed[k]);

            int isnum = 1;
            int digit_count = 0;

            for (int c = 0; arg[c]; c++) {
                if (isdigit(arg[c])) digit_count++;
                else if (arg[c] == '.' || arg[c] == '-' || arg[c] == '+')
                    continue;
                else {
                    isnum = 0;
                    break;
                }
            }

            if (isnum && digit_count > 0)
                set_num(funcs[fidx].args[k], atof(arg), scope + 1);
            else
                set_str(funcs[fidx].args[k], arg, scope + 1);
        }

        return_flag = 0;
        return_value = 0;

        for (int j = 0; j < funcs[fidx].end - funcs[fidx].start; j++) {
            run_goofy_line_local(funcs[fidx].code[j], scope + 1);
            if (return_flag) break;
        }

        return;
    }

skip_call:
    return;
}



void run_goofy_file(char *path) {

    FileContent fc = load_file(path);


    for (int i = 0; i < fc.count; i++) {

        char *line = trim(fc.lines[i]);

        if (strncmp(line, "make", 4) == 0) {

            Function *fn = &funcs[func_count++];

            sscanf(line, "make %s %s %s %s do",
                   fn->name, fn->args[0], fn->args[1], fn->args[2]);

            fn->argc = 0;
            if (fn->args[0][0]) fn->argc++;
            if (fn->args[1][0]) fn->argc++;
            if (fn->args[2][0]) fn->argc++;

            int j = i + 1;
            int idx = 0;

            while (j < fc.count && strstr(fc.lines[j], "done") == NULL) {
                fn->code[idx++] = fc.lines[j];
                j++;
            }

            fn->start = i + 1;
            fn->end = j;

            i = j;
        }
    }

    for (int i = 0; i < fc.count; i++) {

        char *line = trim(fc.lines[i]);

        if (strncmp(line, "make", 4) == 0) {
            while (i < fc.count && strstr(fc.lines[i], "done") == NULL)
                i++;
            continue;
        }


        if (strncmp(line, "loop", 4) == 0) {

            char left[64], cond[4];
            double right;
            sscanf(line, "loop %s %s %lf do", left, cond, &right);

            int start = i + 1;
            int end = start;

            while (end < fc.count && strstr(fc.lines[end], "done") == NULL)
                end++;

            while (1) {

                Var *v = find_var(left);
                double val = (v ? v->value.num : atof(left));

                int ok = 0;

                if (strcmp(cond, "<") == 0) ok = val < right;
                if (strcmp(cond, ">") == 0) ok = val > right;
                if (strcmp(cond, "<=") == 0) ok = val <= right;
                if (strcmp(cond, ">=") == 0) ok = val >= right;
                if (strcmp(cond, "==") == 0) ok = val == right;
                if (strcmp(cond, "!=") == 0) ok = val != right;

                if (!ok) break;

                for (int j = start; j < end; j++)
                    run_goofy_line_local(fc.lines[j], 0);

                if (return_flag) break;
            }

            i = end;
            continue;
        }


        if (strncmp(line, "repeat", 6) == 0) {
            int times;
            sscanf(line, "repeat %d do", &times);
            
            int start = i + 1;
            int end = start;
            
            while (end < fc.count && strstr(fc.lines[end], "done") == NULL)
                end++;
            
            for (int t = 0; t < times; t++) {
                for (int j = start; j < end; j++) {
                    run_goofy_line_local(fc.lines[j], 0);
                    if (return_flag) break;
                }
                if (return_flag) break;
            }
            
            i = end;
            continue;
        }

        if (strncmp(line, "smash", 5) == 0) {
            char left[64], cond[4];
            double right;
            sscanf(line, "smash %s %s %lf do", left, cond, &right);
            
            int start = i + 1;
            int end = start;
            int else_start = -1;
            

            while (end < fc.count) {
                if (strstr(fc.lines[end], "boink") != NULL) {
                    else_start = end + 1;
                }
                if (strstr(fc.lines[end], "done") != NULL) {
                    break;
                }
                end++;
            }
            
            Var *v = find_var(left);
            double val = (v ? v->value.num : atof(left));
            
            int ok = 0;
            if (strcmp(cond, "<") == 0) ok = val < right;
            if (strcmp(cond, ">") == 0) ok = val > right;
            if (strcmp(cond, "<=") == 0) ok = val <= right;
            if (strcmp(cond, ">=") == 0) ok = val >= right;
            if (strcmp(cond, "==") == 0) ok = val == right;
            if (strcmp(cond, "!=") == 0) ok = val != right;
            
            if (ok) {

                for (int j = start; j < end; j++) {
                    if (else_start != -1 && j >= else_start) break;
                    run_goofy_line_local(fc.lines[j], 0);
                    if (return_flag) break;
                }
            } else if (else_start != -1) {

                for (int j = else_start; j < end; j++) {
                    run_goofy_line_local(fc.lines[j], 0);
                    if (return_flag) break;
                }
            }
            
            i = end;
            continue;
        }

        run_goofy_line(line);

        if (strncmp(line, "shutup", 6) == 0)
            exit(0);
    }

    free_file(fc);
}
