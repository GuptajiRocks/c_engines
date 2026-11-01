#include <stdio.h>

int main(int argc, char *argv[]) {
  if (argc == 1) {
    printf("Not enough Parameters! ---> Please provide path\n");
  }

  for (int i = 1; i < argc; i++) {
    char* path = argv[i];
    FILE* fptr = fopen(path, "w");

    if (fptr == NULL) {
      perror("Unable to touch file\n");
    }

    fclose(fptr);
  }

  return 0;
}
