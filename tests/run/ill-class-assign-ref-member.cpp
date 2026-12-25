// expect: ill-formed
// [class.copy.assign]/7: a reference member makes the copy assignment operator deleted
struct S { int& r; }; int main() { int x = 0, y = 1; S a{x}, b{y}; a = b; return x; }
