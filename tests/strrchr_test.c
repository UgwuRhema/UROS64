#include <stdio.h>
#include <string.h>

int
main(int argc, char *argv[])
{
	char *path = "docs/doc_file.txt";
	char *res;
	char *r2;
	r2 = strchr(path, '/');
	res = strrchr(path, '/');
	const char *filename = (res) ? res + 1 : path;
	printf("%s and %s\n", r2, filename);
}
