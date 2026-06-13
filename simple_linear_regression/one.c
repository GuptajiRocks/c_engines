/*
 * ********************************************************
 * **************** Regression Module *********************
 * ************ Written by - Arihant Gupta ****************
 * **************** Date: 9th Apr, 2026 *******************
 * ********************************************************
 */

#include <stdio.h>
#include <stdlib.h>

// two variable read_csv
// this is being done, so as to design a basic regression engine implementing simple regression function

// a struct reg_props designed to store the values of the dataframe
struct reg_props {
  int len; //length of the file
  int* arr1; //independent variable
  int* arr2; //dependent variable
  int tot_x1, tot_x2; //total of x and y resp.
  double m_x1, m_x2; // mean of x and y resp.
  double numer, denom; // numer and denom formulae 
  double eq_m, eq_c; // eqn values of m and c.
};

struct reg_props read_csv(char* arr) {
  /*
   * This function first initializes an empty struct reg_props variable.
   * Then the filename it accepted, it initializes it using a FILE pointer in read mode.
   * In its first iteration, moving line by line, the length is calculated.
   */
  struct reg_props s = {0, NULL, NULL, 0, 0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
  char buffer[100];
  int x1, x2 = 0;

  FILE* fptr = fopen(arr, "r");

  while (fgets(buffer, sizeof(buffer), fptr)) {
    s.len++;
  }

  rewind(fptr);

  s.arr1 = malloc(sizeof(int) * s.len);
  s.arr2 = malloc(sizeof(int) * s.len);

  for (int i = 0; i < s.len; i++) {
    fscanf(fptr,"%d,%d", &x1, &x2);
    printf("%d,%d\n", x1, x2);
    s.arr1[i] = x1;
    s.arr2[i] = x2;
    s.tot_x1 += x1;
    s.tot_x2 += x2;
  }
  fclose(fptr);

  s.m_x1 = (double)s.tot_x1 / s.len;
  s.m_x2 = (double)s.tot_x2 / s.len;

  return s;
}

struct reg_props eqn(struct reg_props val) {
  for (int i = 0; i < val.len; i++) {
    val.numer += ((val.arr2[i] - val.m_x2) * (val.arr1[i] - val.m_x1));
  }
  //printf("Numerator: %.2f\n", val.numer);

  for (int i = 0; i < val.len; i++) {
    val.denom += ((val.arr1[i] - val.m_x1) * (val.arr1[i] - val.m_x1));
  }

  val.eq_m = val.numer / val.denom;
  val.eq_c = (val.m_x2) - ((val.eq_m)*(val.m_x1));

  return val;
}



int main() {
  struct reg_props main = {0, NULL, NULL, 0, 0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
  main = read_csv("test2.txt");
  main = eqn(main);
  printf("Mean of X1: %.2f\n", main.m_x1);
  printf("Mean of X2: %.2f\n", main.m_x2);
  //printf("Total of X1: %d\n", main.tot_x1);
  printf("Equation of the Line is: y = %.2fx + %.2f\n", main.eq_m, main.eq_c); 

  free(main.arr1);
  free(main.arr2);
  return 0;
}

