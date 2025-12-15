#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "interpreter.h"

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Usage: goofy <file.goofy>\n");
        return 1;
    }

    run_goofy_file(argv[1]);
    return 0;
}
