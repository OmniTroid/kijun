// expect: ill-formed
// [over.match.viable]/2, [basic.stc.dynamic.general]/2 (S67): without <new>, the implicitly declared operator new(std::size_t)
// takes one argument, and operator new(std::size_t, std::align_val_t)'s second parameter no int converts to
int main() { void* p = operator new(4, 5); return p ? 0 : 1; }
