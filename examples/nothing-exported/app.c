/* A program that offers no name. A linker's GNU hash table then covers none, and
 * some state its first hashed name as the one after the null symbol: the number
 * of the names is not in that table (0.10.9). The image imports by relocations
 * that name those symbols, and prints a line. */
typedef unsigned long kal_uintptr;
struct kal_stream { kal_uintptr h; };

struct kal_stream kal_stdout(void);
long kal_stream_write(struct kal_stream, const void*, kal_uintptr);
_Noreturn void kal_exit(int code);

void ok_main(void)
{
    static const char said[] = "nothing exported, and started\n";
    kal_stream_write(kal_stdout(), said, sizeof said - 1);
    kal_exit(0);
}
