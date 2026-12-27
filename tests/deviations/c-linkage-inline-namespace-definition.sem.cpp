// expect: exit 0
// [dcl.link]/7, [dcl.inline]/2: two declarations of a function with C language linkage with the same name in
// different namespaces declare one function, so the inline definition in N defines the global m called here.
// GCC does not emit the definition and the program fails to link (catalogue entry
// c-linkage-inline-namespace-definition).
namespace N { extern "C" inline int m() { return 6; } }
extern "C" int m();
int main() { return m() - 6; }
