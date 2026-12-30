// expect: not in the reference yet
// [basic.stc.dynamic.general]/2: operator new(std::size_t) is implicitly declared in every translation unit; a call of it by
// its operator-function-id allocates storage (before S62 called ill-formed, "expected an expression")
int main() { void* p = operator new(4); return p != nullptr ? 0 : 1; }
