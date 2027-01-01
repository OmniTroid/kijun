// expect: ill-formed: line 4: the function 'f' is deleted
// [dcl.fct.def.delete]/2: a qualified call of a deleted function (S86)
namespace N { void f(int) = delete; }
int main() { N::f(1); }
