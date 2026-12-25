// expect: ill-formed
// [stmt.switch]/2: a negative case value does not fit an unsigned condition type
int main() { unsigned u = 1; switch (u) { case -1: return 1; } return 0; }
