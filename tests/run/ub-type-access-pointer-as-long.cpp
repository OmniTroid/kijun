// expect: undefined
// [basic.lval]/11 (S70; before, "internal: integer expected"): an object of type int* read through a glvalue of type long
int main() { int i = 4; int* p = &i; long l = *static_cast<long*>(static_cast<void*>(&p)); return l != 0 ? 0 : 1; }
