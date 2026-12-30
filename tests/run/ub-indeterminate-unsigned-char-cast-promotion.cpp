// expect: undefined
// [basic.indet]/2: a cast to unsigned char carries the indeterminate value, and the promotion of its result is undefined
int main() { unsigned char* c = new unsigned char; int r = (unsigned char)*c + 1; delete c; return r; }
