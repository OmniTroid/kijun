// expect: exit 0
// [basic.lval]/11, [basic.fundamental]/10 (S70: a stop; S80; DESIGN.md component 1: bool has unsigned char's representation, false 0
// and true 1): a bool read through a glvalue of type unsigned char, its byte
int main() { bool b = true; return *static_cast<unsigned char*>(static_cast<void*>(&b)) != 0 ? 0 : 1; }
