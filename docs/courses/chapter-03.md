# Chapter 03：尝试启动百度智能小车

步骤：

1. 下载ssh客户端： Windows 设置 → 可选功能 → OpenSSH 客户端）
2. 笔记本连接无线热点 `tp-link c666`
3. 测试是否可以连接到小车：cmd 下执行 `ping 192.168.2.109`
4. `ssh root@192.168.2.109`，密码 `root`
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

8. 阅读并分析 `step6.c` 程序，在此基础上进行修改，尝试实现自己的功能。

   注意：请将 `step6.c` 复制到自己的目录下进行修改，避免覆盖原文件。
   - 命令行下如何修改文件?
   ```bash
   cd ~/song/202
   vim step6.c
   ```
   不熟悉`vim`的同学可以使用`nano`编辑器：
   ```bash
   nano step6.c
   ```
   用法：
   - `Ctrl + O` 保存文件
   - `Ctrl + X` 退出编辑器

   - 修改后如何编译？
   ```bash
   gcc -o step6 step6.c
   ```

   可尝试完成以下功能：

   - **a. 在输出图像中添加自己的学号或姓名（作为作业提交到学习通作业区）。**
   - b. 在输出图像中添加网格线。
   - c. 将输出图像转换为黑白色。


### 用到的 Linux 命令

- `ls`：列出当前目录中的文件和文件夹（`list` 的简写）
- `cd`：切换当前目录（`change directory` 的简写）
- `mkdir`：创建新目录（`make directory` 的简写）
- `cp`：复制文件或目录（`copy` 的简写）
