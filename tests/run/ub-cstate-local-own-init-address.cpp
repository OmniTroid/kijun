// expect: undefined: a non-static member of an object referred to before its constructor begins [class.cdtor]/1
// [class.cdtor]/1 (and /3: "to form a pointer to ... a direct non-static member of an object obj, the
// construction of obj shall have started"): `&s.a` in s's own initializer forms a pointer to a member
// of s before its constructor begins. Clang and GCC do not diagnose it at run time.
struct S { int* p; int a; S(int* q) : p(q), a(1) {} };
int main() { S s(&s.a); return *s.p; }
