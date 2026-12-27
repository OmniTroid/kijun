// expect: undefined
// [dcl.type.cv]/4: a modification of a string literal object ([lex.string]/1: an array of const char)
int main() { const char* p = "ab"; *const_cast<char*>(p) = 'x'; return 0; }
