// expect: not in the reference yet
// [namespace.def]/5: an inline namespace
inline namespace V { int x = 6; }
int main() { return x; }
