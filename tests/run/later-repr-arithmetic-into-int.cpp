// expect: not in the reference yet
// [expr.add]/6, [basic.lval]/11 (S80, S70; docs/UNCLEAR.md): byte 1 of an int through pointer arithmetic on unsigned char*, which
// steps into its object representation (the draft names no rule for it)
int main() { int x = 0x0201; unsigned char* p = static_cast<unsigned char*>(static_cast<void*>(&x)); return p[1] == 2 ? 0 : 1; }
