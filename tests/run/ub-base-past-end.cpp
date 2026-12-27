// expect: undefined: a pointer past the end of an object converted to a pointer to a base class [conv.ptr]/3, [defns.undefined]
// [conv.ptr]/3 gives a result for a pointer to an object of the derived class only, so a pointer past the end of an
// array converted to a pointer to a base class has undefined behavior ([defns.undefined]; S46, before a limit: not
// modelled). Clang and GCC do not diagnose it at run time.
struct B { int b; }; struct D : B { int d; }; int main() { D arr[2]{}; B* p = arr + 2; return p != nullptr; }
