// expect: undefined
// [dcl.type.cv]/4: a modification of the temporary a parameter of type const int& binds ([dcl.init.ref]/5)
int g(const int& r) { const_cast<int&>(r) = 3; return r; }
int main() { return g(1); }
