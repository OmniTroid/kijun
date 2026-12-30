// expect: undefined
// [basic.indet]/2: a compound assignment reads the indeterminate value of its left operand and promotes it: undefined
int main() { unsigned char* p = new unsigned char; unsigned char d = *p; d += 1; delete p; return 0; }
