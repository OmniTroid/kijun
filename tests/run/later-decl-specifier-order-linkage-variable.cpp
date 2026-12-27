// expect: not in the reference yet
// [dcl.link]/8: a variable declared directly in a linkage-specification is treated as if declared extern, with an
// initializer a definition; extern variables are outside the subset (before S41 this was called ill-formed,
// "expected '('")
extern "C" int x = 1;
int main() { return x - 1; }
