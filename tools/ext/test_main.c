/* 外付けモジュール（updater_test.bin）のテスト。プラグインから呼ばれ、呼び返しと読み書きができるかを返す */
typedef unsigned int u32;
typedef struct {
    u32 version;
    void (*print)(const char *s);   /* プラグイン側の関数を呼び返せるか */
} ExtApi;

static u32 counter;            /* .bss に書けるか */
static u32 table[4] = { 1, 2, 3, 4 };   /* .data を読み書きできるか */

__attribute__((section(".text.entry"))) u32 ext_entry(const ExtApi *api)
{
    if (!api || api->version != 1) return 0xBAD00001;
    counter += 7;
    for (int i = 0; i < 4; ++i) table[i] *= 10;
    api->print("ext: hello from updater_test.bin");
    return 0xE0000000u | (counter << 8) | (table[0] + table[1] + table[2] + table[3]);   /* 期待値 0xE000076E */
}
