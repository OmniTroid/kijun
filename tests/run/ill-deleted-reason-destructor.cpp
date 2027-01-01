// expect: ill-formed
// [class.dtor]/14: a potentially invoked destructor that is deleted; the message has the text of its unevaluated-string (S89)
struct S { ~S() = delete("keep"); };
int main() { S s; return 0; }
