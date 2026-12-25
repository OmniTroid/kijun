// expect: ill-formed
// [stmt.switch]/2: no two case constants with the same value
int main() { switch (1) { case 1: return 1; case 2 - 1: return 2; } return 0; }
