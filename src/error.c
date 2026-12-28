#include <stdio.h>
#include <stdlib.h>
#include <windows.h>

#include "error.h"

_Noreturn void fatal_error(const char *what_failed)
{
    DWORD last_err = GetLastError();
    printf("An Error occured: %s failed\nLast err: %lu\n", what_failed, last_err);
    exit(1);
}
