// expect: ill-formed: line 5: the overload set 'f' is named with no target type, and more than one function is selected
// [over.over]/2, /5 (S92): with no target, every function is selected, and more than one remains
int f(int) { return 0; }
int f(long) { return 1; }
int main() { return sizeof(&f); }
