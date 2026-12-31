// expect: ill-formed
// [stmt.dcl]/2: the jump from a switch to a case label in the substatement of an if statement bypasses its
// init-statement's initialization
int main() { int c = 1; switch (c) { if (int y = 2; y) { case 1: return y; } } return 0; }
