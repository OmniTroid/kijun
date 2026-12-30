// expect: undefined
// [basic.indet]/2: converting an indeterminate unsigned char to bool for an if condition is undefined
int main() { unsigned char* c = new unsigned char; unsigned char d = *c; delete c; if (d) return 1; return 0; }
