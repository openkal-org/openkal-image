/* What mcpp puts into a program it composes (docs/native.md): one block that holds the images, here laid by
 * ../../lay.sh. */
__attribute__((aligned(16))) extern const unsigned char mcpp_carried_files[];
const unsigned char mcpp_carried_files[] = {
#embed "../images/carried.bin"
};
