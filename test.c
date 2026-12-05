#include <stdlib.h>
#include <stdio.h>

int main() {

	int *coll = (int*)malloc(20*sizeof(int));
	free(coll);
	coll[2]= 4;
	printf("%d\n",coll[0]);
	return 0;
}
