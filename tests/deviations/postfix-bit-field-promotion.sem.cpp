// expect: exit 0
// [expr.post.incr]/1, [conv.prom]/5 (MODEL.md section 14, an interpretation): the result of a postfix
// increment of a bit-field is a prvalue of its type, not a converted bit-field
struct S { unsigned u : 8; } s; int main() { return s.u++ - 1 < 0; }
