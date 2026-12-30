// expect: not in the reference yet
// [basic.lval]/11, [basic.fundamental]/10 (S70): a bool read through a glvalue of type unsigned char: bool has the object and value
// representation of an implementation-defined unsigned integer type, and which bit pattern represents true is not specified, so the
// value read is the object representation's, not modelled
int main() { bool b = true; return *static_cast<unsigned char*>(static_cast<void*>(&b)) != 0 ? 0 : 1; }
