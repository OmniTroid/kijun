// expect: ill-formed
// [dcl.init.list]/3: narrowing into the temporary
int main() { long v = 1; const int& r{v}; return r; }
