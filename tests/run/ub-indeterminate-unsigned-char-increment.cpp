// expect: undefined
// [basic.indet]/2: an increment reads the indeterminate value of its operand and promotes it: undefined
int main() { unsigned char* p = new unsigned char; unsigned char d = *p; d++; delete p; return 0; }
