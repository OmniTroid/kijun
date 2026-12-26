// expect: exit 98
// [dcl.link]/7: two declarations of functions with C language linkage of one name declare the same
// entity, whatever namespaces they are in (its example, cut to what the subset has)
namespace A { extern "C" int f(); extern "C" int h(); }
namespace B { extern "C" int f(); }
int A::f() { return 98; }
extern "C" int h() { return 97; }
int main() { return B::f() + A::h() - h(); }
