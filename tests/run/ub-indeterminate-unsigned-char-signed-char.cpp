// expect: undefined
// [basic.indet]/2: a conversion to signed char, not an unsigned ordinary character type, of an indeterminate value is undefined
int main() { unsigned char* c = new unsigned char; signed char d = *c; delete c; return d; }
