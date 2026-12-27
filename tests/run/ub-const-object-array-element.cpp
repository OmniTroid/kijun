// expect: undefined
// [dcl.type.cv]/4: a modification of an element of a const array, by compound assignment
int main() { const int a[2] = {1, 2}; const_cast<int&>(a[1]) += 1; return 0; }
