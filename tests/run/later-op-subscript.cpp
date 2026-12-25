// expect: not in the reference yet
// [over.sub]: a subscripting operator
struct S { int a[2] = {1, 2}; int operator[](int i) const { return a[i]; } };
int main() { S s; return s[1]; }
