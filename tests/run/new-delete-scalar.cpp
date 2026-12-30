// expect: exit 3
// [expr.new], [expr.delete] (S63, before later-new-delete.cpp): a new-expression creating an int with dynamic storage
// duration ([expr.new]/10), its allocation function the implicitly declared operator new(std::size_t)
// ([basic.stc.dynamic.general]/2), and a delete-expression destroying it and deallocating its storage ([expr.delete]/6)
int main() { int* p = new int(3); int v = *p; delete p; return v; }
