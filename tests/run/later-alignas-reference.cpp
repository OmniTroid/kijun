// expect: not in the reference yet: line 4: an alignment-specifier applied to a variable of reference type is not in the reference yet
// [dcl.align]/1, /5 (S77): a reference is a variable ([basic.pre]/5) whose alignment requirement [basic.align] does not give
// (docs/UNCLEAR.md)
int g; alignas(8) int& r = g;
int main() { return r; }
