// button.c
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/gpio/consumer.h>

#define DRIVER_NAME "mygpio"
#define DEVICE_NAME "but0"

static dev_t dev_num;
static struct cdev gpio_cdev;
static struct class *gpio_class;
static struct gpio_desc *gpio_btn;
static struct gpio_desc *gpio_led;

static ssize_t gpio_read(struct file *file, char __user *buf, size_t len, loff_t *off)
{
    char kbuf[16];
    int value;
    int minor = iminor(file->f_inode);

    switch(minor) {
        case 0:
            value = gpiod_get_value(gpio_btn);
            break;
        case 1:
            value = gpiod_get_value(gpio_led);
            break;
        default:
            return -EINVAL;
    }
    
    int n = snprintf(kbuf, sizeof(kbuf), "%d\n", value);

    if (copy_to_user(buf, kbuf, n))
        return -EFAULT;

    return n;
}

static ssize_t gpio_write(struct file *file, const char __user *buf, size_t len, loff_t *off)
{
    char kbuf[16];
    int value;
    int minor = iminor(file->f_inode);

    if (minor == 0)
        return -EINVAL;  // Button is read-only

    if (len >= sizeof(kbuf)-1)
        return -EINVAL;

    if (copy_from_user(kbuf, buf, len))
        return -EFAULT;

    kbuf[len] = '\0';

    if (kstrtoint(kbuf, 0, &value))
        return -EINVAL;

    if (minor == 1) {
        gpiod_set_value(gpio_led, value);
    }

    return len;
}

static struct file_operations gpio_fops = {
    .owner = THIS_MODULE,
    .read  = gpio_read,
    .write = gpio_write,
};

static int gpio_init(void)
{
    int ret;

    ret = alloc_chrdev_region(&dev_num, 0, 255, DRIVER_NAME);
    if (ret)
        return ret;

    cdev_init(&gpio_cdev, &gpio_fops);
    ret = cdev_add(&gpio_cdev, dev_num, 255);
    if (ret)
        goto unregister_region;

    gpio_class = class_create(DRIVER_NAME);
    if (IS_ERR(gpio_class)) {
        ret = PTR_ERR(gpio_class);
        goto del_cdev;
    }

    device_create(gpio_class, NULL, MKDEV(MAJOR(dev_num), MINOR(0)), NULL, "%s-%s", DRIVER_NAME, DEVICE_NAME);

    gpio_btn = gpio_to_desc(583);
    if (!gpio_btn) {
        printk(KERN_ERR "Failed to allocate button GPIO\n");
        ret = -ENODEV;
        goto destroy_device;
    }
    gpiod_direction_input(gpio_btn);

    gpio_led = gpio_to_desc(597);
    if (!gpio_led) {
        printk(KERN_ERR "Failed to allocate LED GPIO\n");
        ret = -ENODEV;
        goto destroy_device;
    }
    gpiod_direction_output(gpio_led, 0);

    device_create(gpio_class, NULL, MKDEV(MAJOR(dev_num), MINOR(1)), NULL, "%s-led", DRIVER_NAME);

    printk(KERN_INFO "%s: loaded (major=%d)\n", DRIVER_NAME, MAJOR(dev_num));
    return 0;

destroy_device:
    device_destroy(gpio_class, dev_num);
    device_destroy(gpio_class, dev_num+1);
    class_destroy(gpio_class);
del_cdev:
    cdev_del(&gpio_cdev);
unregister_region:
    unregister_chrdev_region(dev_num, 255);
    return ret;
}

static void gpio_exit(void)
{
    device_destroy(gpio_class, dev_num);
    device_destroy(gpio_class, dev_num+1);
    class_destroy(gpio_class);
    cdev_del(&gpio_cdev);
    unregister_chrdev_region(dev_num, 255);
    printk(KERN_INFO "%s: unloaded\n", DRIVER_NAME);
}

module_init(gpio_init);
module_exit(gpio_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Peter HM <phm@ece.au.dk>");
MODULE_DESCRIPTION("GPIO char driver with button and LED");
