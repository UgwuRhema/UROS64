#include <stdio>
int main(){
    FILE *fd = fopen("f.txt", "rw");
	const char *buffer = "I am Frantic Human!(Don't know what that means);";
    fwrite(buffer, sizeof(char), sizeof(buffer), fd);
	fclose(fd);
    return 0;
}
