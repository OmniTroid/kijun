// expect: exit 0
// [basic.stc.dynamic.general]/2, [over.call.func]/3, [new.delete.single]/1, /10 (S67): operator new(std::size_t) and operator
// delete(void*) are implicitly declared in every translation unit; a call of them by their operator-function-ids allocates
// storage holding no object and deallocates it (before S62 called ill-formed, "expected an expression"; S62 to S66 a stop)
int main() { void* p = operator new(4); int r = p != nullptr ? 0 : 1; operator delete(p); return r; }
