/* Amer Karim Beam Calculator: simply supported beam, point load P at a, length L.
   Reactions, max bending moment. Build: gcc beam.c -o beam -lm */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
void beam(double L,double P,double a,double*RA,double*RB,double*Mmax){
  *RB=P*a/L; *RA=P-*RB; *Mmax=*RA*a; }
#ifndef TESTING
int main(int c,char**v){ if(c<4){puts("usage: beam L P a");return 1;}
  double L=atof(v[1]),P=atof(v[2]),a=atof(v[3]),A,B,M;
  if(L<=0||a<0||a>L){puts("bad input");return 1;}
  beam(L,P,a,&A,&B,&M); printf("RA=%.4f RB=%.4f Mmax=%.4f\n",A,B,M); return 0;}
#endif
