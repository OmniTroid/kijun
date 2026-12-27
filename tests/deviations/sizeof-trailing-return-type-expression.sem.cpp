// expect: exit 0
// [dcl.ambig.res]/2's example: `sizeof(B()->C[1]);  // OK, sizeof(expression)`
typedef struct BB { int C[2]; } *B, C;
int main() { return sizeof(B()->C[1]) == sizeof(int) ? 0 : 1; }
