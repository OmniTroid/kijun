// expect: ill-formed
// [dcl.link]/7: a function with C language linkage and a variable that belongs to the global scope,
// of one name, declare the same entity, which is ill-formed (its example: A::x)
int x;
namespace A { extern "C" int x(); }
int main() { return 0; }
