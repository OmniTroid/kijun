// expect: ill-formed
// [class.copy.ctor]/10 (S90): the defaulted copy constructor of a class with a non-static data member of rvalue reference type is deleted
struct S { int&& r; }; int main() { int i = 1; S a{static_cast<int&&>(i)}; S b = a; return b.r; }
