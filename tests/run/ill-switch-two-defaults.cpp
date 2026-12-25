// expect: ill-formed
// [stmt.switch]/3
int main() { switch (1) { default: return 1; default: return 2; } }
