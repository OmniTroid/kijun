// expect: not in the reference yet: line 3: an attribute is not in the reference yet
// [dcl.attr.grammar]/1 (S77): an attribute-specifier other than an alignment-specifier in the attribute-specifier-seq
alignas(8) [[maybe_unused]] int x;
int main() { return 0; }
