// expect: ill-formed
// [stmt.dcl]/2: the jump from a switch to a case label in the substatement of a while statement whose condition declares
// a variable bypasses its initialization
int main() { int c = 1; switch (c) { while (int k = 0) { case 1: return k + 3; } } return 0; }
