// [dcl.ambig.res]/1's example: `S a(B()->C);  // object declaration` (its execution is undefined: B() is a null
// pointer value; the reference's outcome is tests/run's ub-dcl-ambig-res-trailing-arrow.cpp)
struct S { S(int*) {} };
typedef struct BB { int C[2]; } *B, C;
int main() { S a(B()->C); return 0; }
