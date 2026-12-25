// expect: ill-formed
// [dcl.init.aggr]/6: a reference member without an initializer
struct R { int a; int& r; }; int main() { R x = {1}; return 0; }
