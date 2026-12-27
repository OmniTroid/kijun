// expect: exit 0
// [dcl.ambig.res]/2's example: `sizeof(int(unsigned(a)));  // expression`, a functional cast: sizeof(int)
int main() { signed char a = 3; return sizeof(int(unsigned(a))) == sizeof(int) ? 0 : 1; }
