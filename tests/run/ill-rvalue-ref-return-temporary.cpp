// expect: ill-formed
// [stmt.return]/6 (S90): a returned rvalue reference bound to a temporary
int&& f() { return 1; } int main() { return 0; }
