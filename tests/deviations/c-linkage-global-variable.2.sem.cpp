// expect: ill-formed
// [dcl.link]/7: a variable of the global scope declared after a function with C language linkage of
// its name in a namespace declares the same entity
namespace A { extern "C" int x(); }
int x;
int main() { return 0; }
