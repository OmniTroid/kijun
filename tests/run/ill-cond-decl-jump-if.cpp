// expect: ill-formed
// [stmt.dcl]/2: the jump from a switch to a case label in the substatement of an if statement whose condition declares
// a variable bypasses its initialization
int main() { int c = 1; switch (c) { case 0: if (int y = 1) { case 1: return y; } } return 0; }
