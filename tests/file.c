#include <stdio>
int main(){
    FILE *fd = fopen("f.txt", "rw");
    fclose(fd);
    return 0;
}