// expect: exit 0
// [basic.stc.dynamic.general]/2 (S67): without <new>, operator delete(void*, std::size_t) is implicitly declared, and an
// integer argument converts to std::size_t ([conv.integral]); the size argument the allocation function's ([new.delete.single]/11)
int main() { void* p = operator new(4); operator delete(p, 4); void* q = operator new[](12); operator delete[](q, 12); return 0; }
