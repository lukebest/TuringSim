
任务：在内部的路由表导出里找一行，原样抄回。
1. 找 *_router_Req.txt（或等价文件）里 dst 为 0x252 的行。
2. 抄回 select= 的值，以及每个 path= 末端 <ring=,cs=> 的两个数字。
3. 不要抄整行，只抄：「select=N; path0=ringR,csC; path1=...;」
且只取 src 对应的那个端口（若有多行，任选 src 最小的一行）。
