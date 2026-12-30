// expect: exit 6
// [expr.delete]/5 (S64): the elements of a class with a trivial destructor deleted by an array delete expression
struct T { int a; };
int main() { T* p = new T[3]{{1}, {2}, {3}}; int v = p[0].a + p[1].a + p[2].a; delete[] p; return v; }
