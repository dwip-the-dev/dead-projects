#include "lexer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

FileContent load_file(char *path) {
    FILE *f = fopen(path, "r");
    if (!f) {
        printf("Could not open file %s\n", path);
        exit(1);
    }

    FileContent fc;
    fc.count = 0;
    fc.lines = malloc(sizeof(char*) * 2048);

    char buffer[2048];
    while (fgets(buffer, sizeof(buffer), f)) {
        fc.lines[fc.count] = strdup(buffer);
        fc.count++;
    }

    fclose(f);
    return fc;
}

void free_file(FileContent fc) {
    for (int i = 0; i < fc.count; i++)
        free(fc.lines[i]);
    free(fc.lines);
}
