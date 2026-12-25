// expect: ill-formed
// [dcl.init.list]/7: the midpoint above the largest float rounds to infinity
int main() { float f{3.4028235677973366e38}; return f > 0; }
