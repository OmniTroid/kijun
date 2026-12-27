// expect: ill-formed
// [expr.static.cast]/5, [dcl.init.ref]/5.2: `int& t(1);` is ill-formed, so static_cast<int&>(1) is
int main() { int& r = static_cast<int&>(1); return r; }
