// expect: ill-formed
// [dcl.align]/2, [basic.align]/4 (S77): -8 is no alignment value
alignas(-8) int x;
int main() { return 0; }
