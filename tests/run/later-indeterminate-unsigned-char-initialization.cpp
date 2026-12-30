// expect: not in the reference yet
// [basic.indet]/2 (S71; before, called undefined): an unsigned char object initialized from the indeterminate value of an unsigned
// char with dynamic storage duration is initialized to an indeterminate value, which is defined; the machine does not carry
// indeterminate values through the uses /2 allows
int main() { unsigned char* p = new unsigned char; unsigned char c = *p; (void)c; delete p; return 0; }
