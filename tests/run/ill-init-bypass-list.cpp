// expect: ill-formed
// [stmt.dcl]/2
int main() { switch (1) { int x{}; case 1: return x; } return 0; }
