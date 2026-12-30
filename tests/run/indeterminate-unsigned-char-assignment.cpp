// expect: exit 0
// [basic.indet]/2: an indeterminate value of unsigned char type replaces the value of the unsigned char object a simple
// assignment's left operand refers to (before S72, a stop), then is assigned on
int main() { unsigned char* p = new unsigned char; unsigned char d = 5; d = *p; unsigned char e = 1; e = d; (void)e; delete p; return 0; }
