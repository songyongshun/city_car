#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/videodev2.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <errno.h>

int main(void)
{
    int fd = open("/dev/video0", O_RDWR);
    if (fd < 0)
    {
        perror("打开设备失败");
        return -1;
    }

    // 设置摄像头采集格式
    struct v4l2_format vfmt;
    vfmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    vfmt.fmt.pix.width = 640;
    vfmt.fmt.pix.height = 480;
    vfmt.fmt.pix.pixelformat = V4L2_PIX_FMT_MJPEG;

    int ret = ioctl(fd, VIDIOC_S_FMT, &vfmt);
    if (ret < 0)
    {
        perror("设置格式失败1");
        close(fd);
        return -1;
    }

    // 验证设置是否生效
    memset(&vfmt, 0, sizeof(vfmt));
    vfmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    ret = ioctl(fd, VIDIOC_G_FMT, &vfmt);
    if (ret < 0)
    {
        perror("获取格式失败");
        close(fd);
        return -1;
    }
    printf("当前格式: %dx%d, fourcc: %c%c%c%c\n",
           vfmt.fmt.pix.width, vfmt.fmt.pix.height,
           (char)(vfmt.fmt.pix.pixelformat & 0xFF),
           (char)((vfmt.fmt.pix.pixelformat >> 8) & 0xFF),
           (char)((vfmt.fmt.pix.pixelformat >> 16) & 0xFF),
           (char)((vfmt.fmt.pix.pixelformat >> 24) & 0xFF));

    // 申请内核空间
    struct v4l2_requestbuffers reqbuffer;
    reqbuffer.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    reqbuffer.count = 4;
    reqbuffer.memory = V4L2_MEMORY_MMAP;

    ret = ioctl(fd, VIDIOC_REQBUFS, &reqbuffer);
    if (ret < 0)
    {
        perror("申请空间失败");
        close(fd);
        return -1;
    }
    printf("申请到 %d 个缓冲区\n", reqbuffer.count);

    // 映射
    unsigned char *mptr[4];
    unsigned int size[4];
    struct v4l2_buffer mapbuffer;
    mapbuffer.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;

    for (int i = 0; i < 4; i++)
    {
        mapbuffer.index = i;
        ret = ioctl(fd, VIDIOC_QUERYBUF, &mapbuffer);
        if (ret < 0)
        {
            perror("查询内核空间失败");
            for (int j = 0; j < i; j++) munmap(mptr[j], size[j]);
            close(fd);
            return -1;
        }

        mptr[i] = (unsigned char *)mmap(NULL, mapbuffer.length,
                                         PROT_READ | PROT_WRITE, MAP_SHARED,
                                         fd, mapbuffer.m.offset);
        if (mptr[i] == MAP_FAILED)
        {
            perror("内存映射失败");
            for (int j = 0; j < i; j++) munmap(mptr[j], size[j]);
            close(fd);
            return -1;
        }

        size[i] = mapbuffer.length;

        ret = ioctl(fd, VIDIOC_QBUF, &mapbuffer);
        if (ret < 0)
        {
            perror("放回失败");
            munmap(mptr[i], size[i]);
            for (int j = 0; j < i; j++) munmap(mptr[j], size[j]);
            close(fd);
            return -1;
        }
    }

    // 开始采集
    int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    ret = ioctl(fd, VIDIOC_STREAMON, &type);
    if (ret < 0)
    {
        perror("开启失败");
        for (int i = 0; i < 4; i++) munmap(mptr[i], size[i]);
        close(fd);
        return -1;
    }
    printf("采集已启动，等待帧数据...\n");

    // 使用 select 等待数据就绪，最多等 5 秒，避免 DQBUF 无限阻塞
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(fd, &fds);
    struct timeval tv = {5, 0};
    int sel = select(fd + 1, &fds, NULL, NULL, &tv);
    if (sel <= 0)
    {
        if (sel == 0)
            fprintf(stderr, "等待帧数据超时（5秒），摄像头未输出数据\n");
        else
            perror("select 出错");
        ioctl(fd, VIDIOC_STREAMOFF, &type);
        for (int i = 0; i < 4; i++) munmap(mptr[i], size[i]);
        close(fd);
        return -1;
    }

    // 从队列中提取一帧数据
    struct v4l2_buffer readbuffer;
    memset(&readbuffer, 0, sizeof(readbuffer));
    readbuffer.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    readbuffer.memory = V4L2_MEMORY_MMAP;

    ret = ioctl(fd, VIDIOC_DQBUF, &readbuffer);
    if (ret < 0)
    {
        perror("读取数据失败");
        ioctl(fd, VIDIOC_STREAMOFF, &type);
        for (int i = 0; i < 4; i++) munmap(mptr[i], size[i]);
        close(fd);
        return -1;
    }
    printf("成功读取一帧，index=%d, length=%u\n", readbuffer.index, readbuffer.length);

    FILE *file = fopen("my.jpg", "w+");
    if (!file)
    {
        perror("打开文件失败");
        ioctl(fd, VIDIOC_QBUF, &readbuffer);
        ioctl(fd, VIDIOC_STREAMOFF, &type);
        for (int i = 0; i < 4; i++) munmap(mptr[i], size[i]);
        close(fd);
        return -1;
    }
    fwrite(mptr[readbuffer.index], readbuffer.length, 1, file);
    fclose(file);
    printf("照片已保存为 my.jpg\n");

    // 通知内核使用完毕
    ret = ioctl(fd, VIDIOC_QBUF, &readbuffer);
    if (ret < 0)
    {
        perror("放回队列失败");
    }

    // 停止采集
    ret = ioctl(fd, VIDIOC_STREAMOFF, &type);
    if (ret < 0)
    {
        perror("停止采集失败");
    }

    // 释放映射
    for (int i = 0; i < 4; i++)
    {
        munmap(mptr[i], size[i]);
    }

    close(fd);
    return 0;
}
