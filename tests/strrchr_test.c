#include <stdio.h>
#include <string.h>

int
main(int argc, char *argv[])
{
	char *path = "docs/doc_file.txt";
	char *res;
	res = strrchr(path, '/');
	const char *filename = (res) ? res + 1 : path;
	printf("%s\n", filename);
}
