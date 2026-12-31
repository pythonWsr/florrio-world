#include "../../../client/third_party/utf8proc/utf8proc.c"

#include <stdio.h>
#include <string.h>

static int dump(const void *bytes, size_t size) {
  return fwrite(bytes, 1, size, stdout) == size ? 0 : 1;
}

int main(int argc, char **argv) {
  if (argc == 1) {
    printf("{\"propertyBytes\":%zu,\"arrays\":{"
           "\"sequences\":%zu,\"stage1\":%zu,\"stage2\":%zu,"
           "\"properties\":%zu,\"combinations\":%zu}}\n",
           sizeof(utf8proc_property_t), sizeof(utf8proc_sequences),
           sizeof(utf8proc_stage1table), sizeof(utf8proc_stage2table),
           sizeof(utf8proc_properties), sizeof(utf8proc_combinations));
    return 0;
  }
  if (strcmp(argv[1], "sequences") == 0)
    return dump(utf8proc_sequences, sizeof(utf8proc_sequences));
  if (strcmp(argv[1], "stage1") == 0)
    return dump(utf8proc_stage1table, sizeof(utf8proc_stage1table));
  if (strcmp(argv[1], "stage2") == 0)
    return dump(utf8proc_stage2table, sizeof(utf8proc_stage2table));
  if (strcmp(argv[1], "properties") == 0)
    return dump(utf8proc_properties, sizeof(utf8proc_properties));
  if (strcmp(argv[1], "combinations") == 0)
    return dump(utf8proc_combinations, sizeof(utf8proc_combinations));
  if (strcmp(argv[1], "codepoints") == 0) {
    for (utf8proc_int32_t point = 0; point < 0x110000; ++point)
      if (dump(utf8proc_get_property(point), sizeof(utf8proc_property_t))) return 1;
    return 0;
  }
  return 2;
}
