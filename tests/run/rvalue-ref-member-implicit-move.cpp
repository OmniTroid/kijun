// expect: exit 0
// [class.copy.ctor]/8, /10 (S91, lifted from S90's stop): the implicit move constructor of a class whose copy constructor an rvalue reference member deletes is not deleted, and moves the xvalue
struct S { int&& r; }; int main() { int i = 1; S a{static_cast<int&&>(i)}; S b = static_cast<S&&>(a); return b.r - 1; }
