#include <rtthread.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <string.h>

#ifdef RT_USING_FINSH
#include <finsh.h>
#endif

#define COURSEWARE_DIR "/sdcard/courseware/lesson01"
#define COURSEWARE_MANIFEST_PATH COURSEWARE_DIR "/manifest.txt"
#define COURSEWARE_PAGE_PATH_FMT "/sdcard/courseware/lesson01/page_%03d.rgb565"
#define COURSEWARE_PAGE_SIZE (800 * 480 * 2)
#define COURSEWARE_READ_CHUNK 4096
#define COURSEWARE_MANIFEST_BUF_SIZE 256

static rt_uint8_t courseware_read_buf[COURSEWARE_READ_CHUNK];

static rt_int32_t courseware_parse_positive_int(const char *text)
{
    rt_int32_t value = 0;

    while (*text >= '0' && *text <= '9')
    {
        value = value * 10 + (*text - '0');
        text++;
    }

    return value;
}

static int courseware_verify_page(const char *path)
{
    struct stat st;
    int fd;
    int read_len;
    int total = 0;

    if (stat(path, &st) != 0)
    {
        rt_kprintf("courseware: stat failed: %s\n", path);
        return -RT_ERROR;
    }

    if (st.st_size != COURSEWARE_PAGE_SIZE)
    {
        rt_kprintf("courseware: invalid size: %d, expected: %d\n",
                   (int)st.st_size,
                   COURSEWARE_PAGE_SIZE);
        return -RT_ERROR;
    }

    fd = open(path, O_RDONLY);
    if (fd < 0)
    {
        rt_kprintf("courseware: open failed: %s\n", path);
        return -RT_ERROR;
    }

    while ((read_len = read(fd, courseware_read_buf, sizeof(courseware_read_buf))) > 0)
    {
        total += read_len;
    }

    close(fd);

    if (read_len < 0)
    {
        rt_kprintf("courseware: read failed: %s\n", path);
        return -RT_ERROR;
    }

    if (total != COURSEWARE_PAGE_SIZE)
    {
        rt_kprintf("courseware: read size mismatch: %d, expected: %d\n",
                   total,
                   COURSEWARE_PAGE_SIZE);
        return -RT_ERROR;
    }

    rt_kprintf("courseware: verify ok: %s, %d bytes\n", path, total);
    return RT_EOK;
}

static int courseware_read_manifest_pages(void)
{
    char manifest[COURSEWARE_MANIFEST_BUF_SIZE];
    int fd;
    int read_len;
    char *pages;
    int page_count;

    fd = open(COURSEWARE_MANIFEST_PATH, O_RDONLY);
    if (fd < 0)
    {
        rt_kprintf("courseware: manifest not found: %s\n", COURSEWARE_MANIFEST_PATH);
        return -RT_ERROR;
    }

    read_len = read(fd, manifest, sizeof(manifest) - 1);
    close(fd);

    if (read_len <= 0)
    {
        rt_kprintf("courseware: manifest read failed\n");
        return -RT_ERROR;
    }

    manifest[read_len] = '\0';
    pages = strstr(manifest, "pages=");
    if (pages == RT_NULL)
    {
        rt_kprintf("courseware: manifest missing pages\n");
        return -RT_ERROR;
    }

    page_count = courseware_parse_positive_int(pages + 6);
    if (page_count <= 0)
    {
        rt_kprintf("courseware: invalid page count: %d\n", page_count);
        return -RT_ERROR;
    }

    return page_count;
}

static int courseware_verify_all(void)
{
    int page_count;
    int index;
    char path[96];

    page_count = courseware_read_manifest_pages();
    if (page_count <= 0)
    {
        return -RT_ERROR;
    }

    rt_kprintf("courseware: manifest pages=%d\n", page_count);

    for (index = 1; index <= page_count; index++)
    {
        rt_snprintf(path, sizeof(path), COURSEWARE_PAGE_PATH_FMT, index);
        if (courseware_verify_page(path) != RT_EOK)
        {
            rt_kprintf("courseware: verify failed at page %d\n", index);
            return -RT_ERROR;
        }
    }

    rt_kprintf("courseware: all pages verify ok\n");
    return RT_EOK;
}

static int courseware_verify(int argc, char **argv)
{
    if (argc > 1)
    {
        return courseware_verify_page(argv[1]);
    }

    return courseware_verify_all();
}

#ifdef RT_USING_FINSH
MSH_CMD_EXPORT(courseware_verify, verify RGB565 courseware files);
#endif
