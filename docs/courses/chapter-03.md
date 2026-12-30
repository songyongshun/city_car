# Chapter 03：尝试启动百度智能小车

步骤：

1. 下载ssh客户端： Windows 设置 → 可选功能 → OpenSSH 客户端）
2. 笔记本连接无线热点 `tp-link c666`
3. 测试是否可以连接到小车：cmd 下执行 `ping 192.168.2.106`
4. `ssh root@192.168.2.106`，密码 `root`
5. 进入可执行文件目录并运行程序：

   ```bash
   cd workspace/song/icar_autopilot_2026th/build
   ./icar
   ```

观察是否启动小车自检。

6. 进入摄像头调试程序目录并运行程序：

   ```bash
   cd ~/song
   mkdir 202 # 创建目录 202替换为你学号后3位
   cd 202
   cp ../step6 .
   ./step6
   ls   # 检查是否有生成图片文件
   ```

7. 回到本地电脑，把图片文件下载到本地电脑上，查看图片是否正常。
```bash
scp root@192.168.2.109:~/song/202/*.jpg .
```


### 用到的 Linux 命令

- `ls`：列出当前目录中的文件和文件夹（`list` 的简写）
- `cd`：切换当前目录（`change directory` 的简写）
