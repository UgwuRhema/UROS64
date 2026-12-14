#include <stdio.h>
#include <string.h>

int
main(int argc, char *argv[])
{
	char string[] = "\"Fucking hell!\"";
	char final[38] = ""; /*for nothfs names*/
	char *res = strtok(string, "\"");
	while (res)
	{
		if (strlen(res) >= 38) return -1;
		strcat(final, res);
		res = strtok(NULL, "\"");
	}
    //i just changed somethings in temp
	printf("%s\n", final);
	return 0;
}
