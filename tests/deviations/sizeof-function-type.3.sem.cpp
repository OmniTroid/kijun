// expect: exit 0
// [dcl.ambig.res]/2's example: `sizeof(int());  // expression`
int main() { return sizeof(int()) == sizeof(int) ? 0 : 1; }
