// expect: exit 7
// [basic.compound]/6 (S63): after the delete-expression, p and q are not valid in the context of later evaluations; their
// boolean conversion and equality comparisons are implementation-defined, the policy comparing them as pointers to the
// object they pointed to (MODEL.md 9.1's S53 [I], DESIGN.md component 1), as Clang and GCC do
int main() { int* p = new int(3); int* q = p; delete p; int r = 0; if (p) r += 1; if (p == q) r += 2; if (p != nullptr) r += 4; return r; }
