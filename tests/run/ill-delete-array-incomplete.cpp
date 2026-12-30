// expect: ill-formed
// [expr.delete]/4 (S64): the elements an array delete expression deletes have incomplete class type at the point of deletion
struct S;
void g(S* p) { delete[] p; }
int main() { return 0; }
