// expect: not in the reference yet
// [class.copy.ctor]/8, /10 (S90): the implicit move constructor of a class whose copy constructor an rvalue reference member deletes
struct S { int&& r; }; int main() { int i = 1; S a{static_cast<int&&>(i)}; S b = static_cast<S&&>(a); return b.r - 1; }
