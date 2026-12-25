#include <stdio.h>

// Declare the external assembly function
/*extern void listpid(void);

int main(void) {
    printf("Active PIDs:\n");
    listpid();
    printf("Done.\n");
    return 0;
}*/


extern void _start(void);

int main(void) {
    _start();
    return 0;
}

