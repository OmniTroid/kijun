// expect: undefined
// [dcl.type.cv]/4: a modification of [I] a const member of non-class type, initialized by its mem-initializer, modified in the constructor body: a const object within its lifetime, whose own construction is complete though the object it is a member of is under construction (MODEL.md 9.1; Clang and GCC's constant evaluators agree)
struct S { const int a; S() : a(1) { const_cast<int&>(a) = 2; } };
int main() { S s; return s.a; }
