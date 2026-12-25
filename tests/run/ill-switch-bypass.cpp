// expect: ill-formed
// [stmt.dcl]/2: the jump to a case label must not bypass an initialization
int main() { switch (1) { case 0: ; int x = 5; case 1: return x; } return 0; }
