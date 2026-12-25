// expect: ill-formed
// [class.default.ctor]/2: a reference member makes the default constructor deleted
struct R { int& r; }; int main() { R x; return 0; }
