// expect: ill-formed
// [stmt.return]/6: the returned reference binds to a temporary
const int& f() { return 5; } int main() { return f(); }
