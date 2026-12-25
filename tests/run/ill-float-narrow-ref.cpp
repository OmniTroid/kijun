// expect: ill-formed
// [dcl.init.list]/3: narrowing into the temporary
int main() { const int& r{1.0}; return r; }
