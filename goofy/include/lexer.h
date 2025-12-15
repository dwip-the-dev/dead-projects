#ifndef LEXER_H
#define LEXER_H

typedef struct {
    char **lines;
    int count;
} FileContent;

FileContent load_file(char *path);
void free_file(FileContent fc);

#endif
