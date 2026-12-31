// expect: not in the reference yet: a modification through a glvalue of type char or unsigned char of an object of another type than a narrow character type, whose value [expr.assign]/2 (CWG2901) replaces with the value congruent to the value written while implementations replace one byte of its object representation, is not in the reference yet
// [expr.assign]/2, [basic.lval]/11 (S80; MODEL.md 9.1's S80 [I], docs/UNCLEAR.md): byte 0 of an int written through unsigned char:
// the draft's congruence makes x 0, the implementations' byte 256
int main() { int x = 257; *static_cast<unsigned char*>(static_cast<void*>(&x)) = 0; return x == 256 ? 0 : 1; }
