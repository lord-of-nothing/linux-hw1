#include <linux/fs.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/uaccess.h>
#include <linux/wait.h>

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Poorly written kernel module for a home assignment");

static const char* DEVICE = "telegram";
#define BUF_SIZE 1536
#define MESSAGE_LEN_LIMIT 128
static const size_t CHAT_COUNT = 3;
static int major;
static char in_buf[BUF_SIZE];
static char out_buf[BUF_SIZE];
static bool in_ready = false;
static bool out_ready = false;
static wait_queue_head_t que;


static int tg_open(struct inode*, struct file*) {
        printk("!! open\n");
        return 0;
}

static int tg_release(struct inode*, struct file*) {
        printk("!! release\n");
        return 0;
}

static ssize_t tg_read(struct file* file, char* buf, size_t len, loff_t* offset) {
        int minor = iminor(file_inode(file));
        printk("!! read from minor %d\n", minor);

        if (!minor) {
                // честно признаюсь, что код для связи ядра с юзерспейсом писался совместно с Gemini
                if (wait_event_interruptible(que, in_ready)) {
                        return -ERESTARTSYS;
                }
                int copy_len = (strlen(in_buf) < len) ? strlen(in_buf) : len;
                if (copy_to_user(buf, in_buf, copy_len)) {
                        return -EFAULT;
                }
                in_ready = false;
                return copy_len;
        }

        if (minor < 0 || minor > CHAT_COUNT) {
                printk("!! there is no %d chat\n", minor);
                return -EINVAL;
        }

        if (*offset == 0) {
                snprintf(in_buf, BUF_SIZE, "READ %d\n", minor - 1);
                in_ready = true;
                out_ready = false;
                wake_up_interruptible(&que);
        }

        if (wait_event_interruptible(que, out_ready)) {
                return -ERESTARTSYS;
        }
        if (!strncmp(out_buf, "FAILED", 6)) {
                return -EIO;
        }
        int out_len = strlen(out_buf);
        if (*offset >= out_len) {
                return 0;
        }
        len = len > (out_len - *offset) ? out_len - *offset : len;
        if (copy_to_user(buf, out_buf + *offset, len)) {
                return -EFAULT;
        }
        *offset += len;
        return len;
}


static ssize_t tg_write(struct file* file, const char* buf, size_t len, loff_t* offset) {
        int minor = iminor(file_inode(file));
        printk("!! write to minor %d\n", minor);

        if (!minor) {
                size_t copy_len = len < (BUF_SIZE - 1) ? len : BUF_SIZE - 1;
                if (copy_from_user(out_buf, buf, copy_len)) {
                        return -EFAULT;
                }
                out_buf[copy_len] = '\0';
                out_ready = true;
                wake_up_interruptible(&que);
                return len;
        }
        if (minor < 0 || minor > CHAT_COUNT) {
                printk("!! there is no %d chat\n", minor);
                return -EINVAL;
        }
        if (len >= MESSAGE_LEN_LIMIT - 1) {
                printk("!! too long\n");
                return -EINVAL;
        }

        char write_buf[BUF_SIZE];
        size_t copy_len = len < (BUF_SIZE - 1) ? len : BUF_SIZE - 1;
        if (copy_from_user(write_buf, buf, copy_len)) {
                return -EFAULT;
        }
        write_buf[copy_len] = '\0';
        snprintf(in_buf, BUF_SIZE, "WRITE %d %s\n", minor - 1, write_buf);

        in_ready = true;
        out_ready = false;
        wake_up_interruptible(&que);
        if (wait_event_interruptible(que, out_ready)) {
                return -ERESTARTSYS;
        }

        if (!strncmp(out_buf, "FAILED", 6)) {
                printk("!! write failed on server, chat %d\n", minor);
                return -EIO;
        }
        return len;
}



struct file_operations fops = {
        open: tg_open,
        release: tg_release,
        read: tg_read,
        write: tg_write
};

static int __init tg_init(void) {
        major = register_chrdev(0, DEVICE, &fops);
        if (major < 0) {
                printk("!! failed to init; %d\n", major);
                return major;
        }
        init_waitqueue_head(&que);
        printk("!! chat module is loaded, major %d\n", major);
        return 0;
}

static void __exit tg_exit(void) {
        unregister_chrdev(major, DEVICE);
        printk("!! chat module is unloaded\n");
}

module_init(tg_init);
module_exit(tg_exit);



