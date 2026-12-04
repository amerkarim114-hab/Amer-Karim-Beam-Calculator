#define TESTING
#include "beam.c"
#include <assert.h>
int main(){double A,B,M; beam(10,100,5,&A,&B,&M);
 assert(fabs(A-50)<1e-9&&fabs(B-50)<1e-9&&fabs(M-250)<1e-9);
 srand(3); for(int i=0;i<1000;i++){double L=1+rand()%50,P=1+rand()%500,a=L*(rand()%101)/100.0;
  beam(L,P,a,&A,&B,&M); assert(fabs(A+B-P)<1e-9); assert(fabs(B*L-P*a)<1e-6); assert(M<=P*L/4+1e-9);}
 puts("beam tests passed"); return 0;}
