// expect: undefined
// [dcl.type.cv]/4: a modification of a const object by postfix --
int main() { const int c = 3; const_cast<int&>(c)--; return 0; }
