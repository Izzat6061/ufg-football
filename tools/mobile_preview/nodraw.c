// UFG Football 2027: makes the PC preview play without drawing (LD_PRELOAD), about four times real time.
//   gcc -shared -fPIC -o nodraw.so nodraw.c
void glDrawElements(unsigned a,int b,unsigned c,const void*d){}
void glDrawArrays(unsigned a,int b,int c){}
void glDrawElementsInstanced(unsigned a,int b,unsigned c,const void*d,int e){}
void glDrawArraysInstanced(unsigned a,int b,int c,int d){}
void glDrawRangeElements(unsigned a,unsigned b,unsigned c,int d,unsigned e,const void*f){}
