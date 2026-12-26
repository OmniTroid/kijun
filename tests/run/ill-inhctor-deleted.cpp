// expect: ill-formed
// [dcl.fct.def.delete]/2: a selected inherited constructor that is deleted
struct B { int v; B(int x) : v(x) { } B(double) = delete; };
struct D : B { using B::B; };
int main() { D d(1.5); return d.v; }
