// expect: ill-formed: line 4: cannot convert int(*)(int) to void*
// [conv.ptr]/2 (S92): a pointer to function is no object pointer, so it converts to no pointer to void implicitly
int g(int x) { return x; }
int main() { void* v = g; return v == nullptr; }
