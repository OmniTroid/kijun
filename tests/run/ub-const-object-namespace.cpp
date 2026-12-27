// expect: undefined
// [dcl.type.cv]/4: a modification of a const object of namespace scope
const int c = 3;
int main() { int* p = const_cast<int*>(&c); *p = 4; return 0; }
