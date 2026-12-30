// expect: exit 0
// [basic.indet]/2: a member of unsigned char type initialized by a mem-initializer from an indeterminate value, and a default
// member initializer's, is initialized to an indeterminate value
unsigned char* g = new unsigned char;
struct S { unsigned char m; int k; S(unsigned char* p) : m(*p), k(1) {} };
struct T { unsigned char m = *g; int k = 2; };
int main() { S s(g); T t; int r = s.k + t.k - 3; delete g; return r; }
