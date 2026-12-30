// expect: undefined
// [basic.indet]/2: the integral promotion of an indeterminate unsigned char for `==` is undefined
int main() { unsigned char* c = new unsigned char; unsigned char d = *c; bool r = d == 0; delete c; return r; }
