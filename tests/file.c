#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]){
    FILE *fd = fopen("f.txt", "w+");
	if (!fd)
	{
		perror(argv[0]);
		return 1;
	}
	char buffer[] = "I am Frantic Human!(Don't know what that means)\n";
    fwrite(buffer, 1, sizeof(buffer), fd);
	fclose(fd);
    return 0;
}
