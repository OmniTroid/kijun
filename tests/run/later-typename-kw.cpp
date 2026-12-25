// expect: not in the reference yet
// [temp.res.general]/4: `typename` before a qualified name
struct S { typedef int T; };
int main() { typename S::T x = 2; return x; }
