// expect: ill-formed
// [stmt.return]/6: the returned reference is bound to a temporary expression, a static_cast's result designating the
// temporary it binds
const int& f() { return static_cast<const int&>(1); }
int main() { return 0; }
