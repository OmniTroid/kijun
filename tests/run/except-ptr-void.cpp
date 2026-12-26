// expect: exit 4
// [except.throw]/3: a pointer to cv void may be thrown; [except.handle]/1: and caught.
int x; const void* p = &x;
int main() { try { throw p; } catch (const void* q) { return q == &x ? 4 : 1; } }
