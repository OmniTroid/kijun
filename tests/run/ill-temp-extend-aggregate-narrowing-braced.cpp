// expect: ill-formed
// [dcl.init.list]/3.10, /7: a braced initializer of a reference member, copy-list-initializing the temporary it binds,
// with a narrowing conversion
struct C { const char& c; };
int main() { C x{{300}}; return 0; }
