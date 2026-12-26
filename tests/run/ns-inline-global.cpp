// expect: exit 6
// [namespace.def.general]/4, /6: an inline namespace of the global namespace
inline namespace V { int x = 6; }
int main() { return x; }
