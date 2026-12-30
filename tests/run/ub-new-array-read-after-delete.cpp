// expect: undefined
// [basic.compound]/6 (S64): a read through a pointer into storage an array delete expression deallocated
int main() { int* p = new int[2]{1, 2}; delete[] p; return p[0]; }
