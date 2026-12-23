/* An image built with a later openkal than its runner knows: it imports a name
 * no ledger holds (openkal clause 12.5). A runner refuses it before any of it
 * runs, stating the version its note of type 6 names where that is later than
 * the runner's. CI writes such a version there, as the okld of that openkal
 * would; this one, which does not know the name, writes none.
 */
typedef unsigned long kal_uintptr;
typedef long kal_intptr;
struct kal_stream { kal_uintptr h; };

struct kal_stream kal_stdout(void);
kal_intptr kal_stream_write(struct kal_stream, const void*, kal_uintptr);
void kal_example_later(void);

__attribute__((visibility("default"))) int ok_main(void) {
    kal_stream_write(kal_stdout(), "newer: started\n", 15);
    kal_example_later();
    return 0;
}
