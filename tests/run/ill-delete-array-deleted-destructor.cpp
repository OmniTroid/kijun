// expect: ill-formed
// [expr.delete]/5, [class.dtor]/14 (S64): the elements' destructor the array delete expression invokes is deleted
struct S { ~S() = delete; };
void g(S* p) { delete[] p; }
int main() { return 0; }
