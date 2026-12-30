// expect: ill-formed
// [expr.delete]/4 (S63, P3144): the object being deleted has incomplete class type at the point of deletion
struct S;
void f(S* p) { delete p; }
int main() { return 0; }
