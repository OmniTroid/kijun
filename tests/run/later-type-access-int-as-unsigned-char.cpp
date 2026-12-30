// expect: not in the reference yet
// [basic.lval]/11, [basic.types.general]/4 (S70; before, exit 257, a value no unsigned char has): an int read through a glvalue of
// type unsigned char reads the first byte of its object representation, which the machine does not model (build order step 4)
int main() { int x = 257; return *static_cast<unsigned char*>(static_cast<void*>(&x)); }
