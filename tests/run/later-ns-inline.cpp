// expect: not in the reference yet
// [namespace.def.general]/4: an inline namespace
inline namespace V { int x = 6; }
int main() { return x; }
