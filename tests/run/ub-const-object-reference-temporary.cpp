// expect: undefined
// [dcl.type.cv]/4: a modification of the temporary a reference to const binds ([dcl.init.ref]/5: its type is cv1 T4, const int)
int main() { const int& r = 1; const_cast<int&>(r) = 2; return 0; }
