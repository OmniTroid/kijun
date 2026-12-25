// expect: ill-formed
// [dcl.init.general]/8: value-initialization calls the default constructor, which a reference member deletes
struct R { int& r; }; int main() { R x = R(); return 0; }
