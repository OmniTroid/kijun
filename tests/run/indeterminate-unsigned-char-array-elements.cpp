// expect: exit 0
// [basic.indet]/2: the elements of an array new-expression's unsigned char array, indeterminate, initialize an array's elements
int main() { unsigned char* p = new unsigned char[2]; unsigned char a[2] = {p[0], p[1]}; (void)a; delete[] p; return 0; }
