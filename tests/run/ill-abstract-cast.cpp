// expect: ill-formed
// [basic.lval]/9, [class.abstract]/3 (note): an explicit type conversion to an abstract class type
struct S { virtual int f() = 0; };
struct Q : S { int f() override { return 1; } };
int main() { Q q; (void)static_cast<S>(q); return 0; }
