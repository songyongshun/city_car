# Chapter 03：尝试启动百度智能小车

步骤：

1. 下载 electerm（或 Windows 设置 → 可选功能 → OpenSSH 客户端）
2. 笔记本连接无线热点 `tp-link c666`
3. 测试是否可以连接到小车：cmd 下执行 `ping 192.168.2.106`
4. `ssh root@192.168.2.106`，密码 `root`
5. 进入可执行文件目录并运行程序：

   ```bash
   cd workspace/song/icar_autopilot_2026th/build
   ./icar
   ```

观察是否启动小车自检。
