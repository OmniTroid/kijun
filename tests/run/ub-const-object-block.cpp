// expect: undefined
// [dcl.type.cv]/4: a modification of a const block variable
int main() { const int c = 3; const_cast<int&>(c) = 4; return 0; }
