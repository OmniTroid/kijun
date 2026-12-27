// expect: ill-formed
// [dcl.init.list]/3.4, its example `S2 s22 { 1.0, 2, 3 }`, /7: the conversion of a reference member's initializer to the
// type of the temporary it binds is narrowing
struct C { const char& c; };
int main() { C x{300}; return 0; }
