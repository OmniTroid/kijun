// expect: undefined
// [basic.lval]/11 (S70; before, the pointer was read as an int**): an object of type int* read through a glvalue of type int**,
// which is not similar to int* ([conv.qual]/2: different numbers of levels)
int main() { int i = 4; int* p = &i; int** q = *static_cast<int***>(static_cast<void*>(&p)); return q != nullptr ? 0 : 1; }
