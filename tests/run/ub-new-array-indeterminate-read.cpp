// expect: undefined
// [basic.indet]/1, /2 (S64): a default-initialized element of an array of int with dynamic storage duration has an
// indeterminate value
int main() { int n = 2; int* p = new int[n]; int v = p[1]; delete[] p; return v; }
