// expect: ill-formed
// [expr.new]/26, [class.dtor]/14 (S64): an array new-expression creating an array of objects of class type potentially
// invokes the destructor, which is deleted
struct S { ~S() = delete; };
int main() { S* p = new S[2]; (void)p; return 0; }
