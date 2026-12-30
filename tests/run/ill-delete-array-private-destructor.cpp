// expect: ill-formed
// [expr.delete]/5, [class.dtor]/14 (S64): the elements' destructor is not accessible where the array delete expression
// appears
class S { ~S() {} };
void g(S* p) { delete[] p; }
int main() { return 0; }
