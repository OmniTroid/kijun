// expect: undefined
// [dcl.type.cv]/4, [dcl.init.ref]/5 (S90): the temporary a `const int&&` binds is a const object (cv1 T1), so a modification through const_cast is undefined
int main() { const int&& r = 3; const_cast<int&>(r) = 4; return r; }
