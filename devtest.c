#include <linux/init.h>
#include <linux/module.h>
#include <linux/types.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/errno.h>
#include <linux/uaccess.h>
#include <linux/delay.h>
#include <linux/ioport.h>
#include <asm/io.h>
#include <linux/interrupt.h>
#include <linux/gpio.h>

#include "my_ioctl.h"

#define MAX_BUF 26

static unsigned int device_major = 120;
static unsigned int device_minor_start = 0;
static unsigned int device_minor_count = 4;
static dev_t devt;
static struct cdev *my_cdev;

static char rbuf[MAX_BUF];
static char wbuf[MAX_BUF];

#define RP1_PERI_BASE		0x1f00000000UL
#define LED_GPIO		17

/* IO_BANK0 */
#define IO_PHY_BASE		(RP1_PERI_BASE + 0xd0000)
#define IO_PHY_SIZE		0x100
#define IO_GPIOn_CTRL(n)	(0x004 + (n) * 8)

/* SYS_RIO0 */
#define RIO_PHY_BASE		(RP1_PERI_BASE + 0xe0000)
#define RIO_PHY_SIZE		0x4000
#define RIO_IN			0x0008
#define RIO_SET_OUT		0x2000
#define RIO_SET_OE		0x2004
#define RIO_CLR_OUT		0x3000
#define RIO_CLR_OE		0x3004

/* PADS_BANK0 */
#define PADS_PHY_BASE		(RP1_PERI_BASE + 0xf0000)
#define PADS_PHY_SIZE		0x100
#define PADS_GPIOn(n)		(0x04 + (n) * 4)

static volatile unsigned long io_base;
static volatile unsigned long rio_base;
static volatile unsigned long pads_base;

#define GPIO_BASE 569
#define GPIO_KEY_RING 16
#define GPIO_KEY_REVERSE 15

static int irq1, irq2;
static int irq1_enabled = 0;
static int irq2_enabled = 0;

#include <linux/sched.h>
#include <linux/wait.h>
static DECLARE_WAIT_QUEUE_HEAD(waitqueue);
static int ring_flag = 0;
static int reverse_flag = 0;

#include <linux/platform_device.h>
#define DEVICE_NAME "my_pdev"

struct my_platform_config {
	int led_status;
};

#include <linux/version.h>
#include <linux/mod_devicetable.h>
#include <linux/property.h>

static resource_size_t io_phy_base;
static resource_size_t io_phy_size;
static resource_size_t rio_phy_base;
static resource_size_t rio_phy_size;
static resource_size_t pads_phy_base;
static resource_size_t pads_phy_size;
//static int irq_ring = 1;
//static int irq_reverse = 1;
static int led_status;

static void led_init(void)
{
	iowrite32((0x1 << LED_GPIO), (void *)(rio_base + RIO_CLR_OUT));
	iowrite32((0x1 << LED_GPIO), (void *)(rio_base + RIO_SET_OE));
	iowrite32((ioread32((void *)(io_base + IO_GPIOn_CTRL(LED_GPIO))) & ~((0xf << 12) | (0x1f << 0))) | (0x5 << 0), (void *)(io_base + IO_GPIOn_CTRL(LED_GPIO)));
	iowrite32((ioread32((void *)(pads_base + PADS_GPIOn(LED_GPIO))) & ~(0x1 << 7)) | (0x1 << 6), (void *)(pads_base + PADS_GPIOn(LED_GPIO)));
}

static void led_on(void)
{
	iowrite32((0x1 << LED_GPIO), (void *)(rio_base + RIO_SET_OUT));
}

static void led_off(void)
{
	iowrite32((0x1 << LED_GPIO), (void *)(rio_base + RIO_CLR_OUT));
}

static void key_interrupt_init(void)
{
	iowrite32((ioread32((void *)(pads_base + PADS_GPIOn(GPIO_KEY_RING))) & ~(0x3 << 2)) | (0x1 << 6), (void *)(pads_base + PADS_GPIOn(GPIO_KEY_RING)));
	iowrite32((ioread32((void *)(pads_base + PADS_GPIOn(GPIO_KEY_REVERSE))) & ~(0x3 << 2)) | (0x1 << 6), (void *)(pads_base + PADS_GPIOn(GPIO_KEY_REVERSE)));
}

static long device_ioctl(struct file *filp, unsigned int cmd, unsigned long arg)
{
	int ret = 0;

	printk("devtest: device_ioctl (minor = %d)\n", iminor(filp->f_path.dentry->d_inode));
	switch(cmd) {
		case MY_IOCTL_CMD_IRQ1_EN:
			printk("devtest: MY_IOCTL_CMD_IRQ1_EN\n");
			if(!irq1_enabled) {
				enable_irq(irq1);
				irq1_enabled = 1;
			}
			break;

		case MY_IOCTL_CMD_IRQ1_DIS:
			printk("devtest: MY_IOCTL_CMD_IRQ1_DIS\n");
			if(irq1_enabled) {
				disable_irq(irq1);
				irq1_enabled = 0;
			}
			break;

		case MY_IOCTL_CMD_IRQ2_EN:
			printk("devtest: MY_IOCTL_CMD_IRQ2_EN\n");
			if(!irq2_enabled) {
				enable_irq(irq2);
				irq2_enabled = 1;
			}
			break;

		case MY_IOCTL_CMD_IRQ2_DIS:
			printk("devtest: MY_IOCTL_CMD_IRQ2_DIS\n");
			if(irq2_enabled) {
				disable_irq(irq2);
				irq2_enabled = 0;
			}
			break;

		case MY_IOCTL_CMD_LED_ON:
			printk("devtest: MY_IOCTL_CMD_LED_ON\n");
			led_on();
			led_status = 1;
			break;

		case MY_IOCTL_CMD_LED_OFF:
			printk("devtest: MY_IOCTL_CMD_LED_OFF\n");
			led_off();
			led_status = 0;
			break;

		case MY_IOCTL_CMD_KEY_RING:
			printk("devtest: MY_IOCTL_CMD_KEY_RING\n");
			ring_flag = 0;

			if(wait_event_interruptible(waitqueue, ring_flag != 0)) {
				printk("devtest: interrupted\n");
				//return -ERESTARTSYS;
				return -EINTR;
			}

			ring_flag = 0;
			//if(copy_to_user((int *)arg, &irq_ring, 4)) return -EFAULT;
			break; 

		case MY_IOCTL_CMD_KEY_REVERSE:
			printk("devtest: MY_IOCTL_CMD_KEY_REVERSE\n");
			reverse_flag = 0;

			if(wait_event_interruptible(waitqueue, reverse_flag != 0)) {
				printk("devtest: interrupted\n");
				//return -ERESTARTSYS;
				return -EINTR;
			}

			reverse_flag = 0;
			//if(copy_to_user((int *)arg, &irq_reverse, 4)) return -EFAULT;
			break; 
		
		default:
			printk("devtest: unknown command\n");
			ret = -EINVAL;
			break;
	}

	return ret;
}

static ssize_t device_read(struct file *filp, char __user *buf, size_t count, loff_t *f_pos)
{
	printk("devtest: device_read (minor = %d)\n", iminor(filp->f_path.dentry->d_inode));
	return 0;
}

static ssize_t device_write(struct file *filp, const char __user *buf, size_t count, loff_t *f_pos)
{
	printk("devtest: device_write (minor = %d)\n", iminor(filp->f_path.dentry->d_inode));
	return 0;
}

static int device_open(struct inode *inode, struct file *filp)
{
	printk("devtest: device_open (minor = %d)\n", iminor(inode));
	return 0;
}

static int device_release(struct inode *inode, struct file *filp)
{
	printk("devtest: device_release\n");
	return 0;
}


static const struct file_operations my_fops = {
	.owner = THIS_MODULE,
	.open = device_open,
	.release = device_release,
	.read = device_read,
	.write = device_write,
	.unlocked_ioctl = device_ioctl,
};

irqreturn_t key_isr_ring(int irq, void *dev_id)
{
	printk("devtest: %s()\n", __FUNCTION__);
	return IRQ_WAKE_THREAD;
}

irqreturn_t key_isr_reverse(int irq, void *dev_id)
{
	printk("devtest: %s()\n", __FUNCTION__);
	reverse_flag = 1;
	wake_up_interruptible(&waitqueue);
	return IRQ_WAKE_THREAD;
}

irqreturn_t key_isr_threaded_ring(int irq, void *dev_id)
{
	u32 val;
	
	printk("devtest: %s()\n", __FUNCTION__);
	msleep(20);
	//debouncing 
	val = ioread32((void *)(rio_base + RIO_IN));
	if ((val & (0x1 << GPIO_KEY_RING)) == 0) {
		printk("devtest: %s() - valid press\n", __FUNCTION__);
		ring_flag = 1;
		wake_up_interruptible(&waitqueue);
	} else {
		printk("devtest: %s() - noise ignored\n", __FUNCTION__);
	}
	
	return IRQ_HANDLED;
}

irqreturn_t key_isr_threaded_reverse(int irq, void *dev_id)
{
	printk("devtest: %s()\n", __FUNCTION__);
	if(led_status) led_off();
	led_status = 0;
	return IRQ_HANDLED;
}

static const struct of_device_id my_pdev_of_match[] = {
	{ .compatible = "my-pdev", },
	{ },
};
MODULE_DEVICE_TABLE(of, my_pdev_of_match);


static int driver_probe(struct platform_device *pdev)
{
	int ret, i;
	struct resource *res;

	printk("devtest: device_init\n");

	devt = MKDEV(device_major, device_minor_start);
	ret = register_chrdev_region(devt, device_minor_count, "my_device");
	if(ret < 0) {
		printk("devtest: can't get major %d\n", device_major);
		goto err0;
	}

	my_cdev = cdev_alloc();
	my_cdev->ops = &my_fops;
	my_cdev->owner = THIS_MODULE;
	ret = cdev_add(my_cdev, devt, device_minor_count);
	if(ret) {
		printk("devtest: can't add device %d\n", devt);
		goto err1;
	}

	/* init buffers */
	for(i=0; i<MAX_BUF; i++) rbuf[i] = 'A' + i;
	for(i=0; i<MAX_BUF; i++) wbuf[i] = 0;

	res = platform_get_resource(pdev, IORESOURCE_MEM, 0);
	if (!res) {
		printk("devtest: can't allocate resource\n");
		ret = -ENODEV;
		goto err9;
	}
	io_phy_base = res->start;
	io_phy_size = res->end - res->start;

	res = platform_get_resource(pdev, IORESOURCE_MEM, 1);
	if (!res) {
		printk("devtest: can't allocate resource\n");
		ret = -ENODEV;
		goto err9;
	}
	rio_phy_base = res->start;
	rio_phy_size = res->end - res->start;

	res = platform_get_resource(pdev, IORESOURCE_MEM, 2);
	if (!res) {
		printk("devtest: can't allocate resource\n");
		ret = -ENODEV;
		goto err9;
	}
	pads_phy_base = res->start;
	pads_phy_size = res->end - res->start;

	irq1 = platform_get_irq(pdev, 0);
	if (irq1 <= 0) {
		printk("devtest: can't find IRQ 1\n");
		ret = -ENODEV;
		goto err9;
	}
	irq2 = platform_get_irq(pdev, 1);
	if (irq2 <= 0) {
		printk("devtest: can't find IRQ 2\n");
		ret = -ENODEV;
		goto err9;
	} 

	struct device *dev = &pdev->dev;

	if(device_property_read_u32(dev, "led_status", &led_status)) {
		goto err9;
	}

	io_base = (unsigned long)ioremap(io_phy_base, io_phy_size);
	if (io_base == 0) {
		printk("devtest: ioremap error\n");
		ret = -EIO;
		goto err5;
	}

	rio_base = (unsigned long)ioremap(rio_phy_base, rio_phy_size);
	if (rio_base == 0) {
		printk("devtest: ioremap error\n");
		ret = -EIO;
		goto err6;
	}

	pads_base = (unsigned long)ioremap(pads_phy_base, pads_phy_size);
	if (pads_base == 0) {
		printk("devtest: ioremap error\n");
		ret = -EIO;
		goto err7;
	}

	led_init();
	if(led_status == 0) led_off();
	else led_on();

	key_interrupt_init();

	if(request_threaded_irq(irq1, key_isr_ring, key_isr_threaded_ring, 0, "key_int_ring", NULL)) {
		printk("devtest: IRQ %d is not free\n", irq1);
		ret = -EIO;
		goto err8;
	}

	if(request_threaded_irq(irq2, key_isr_reverse, key_isr_threaded_reverse, 0, "key_int_reverse", NULL)) {
		printk("devtest: IRQ %d is not free\n", irq2);
		ret = -EIO;
		goto err_irq2;
	}

	printk("devtest: IRQ %d, %d is enabled\n", irq1, irq2);
	irq1_enabled = 1;
	irq2_enabled = 1;

	return 0;
err_irq2:
	free_irq(irq1, NULL);
err8:
	iounmap((void *)pads_base);
err7:
	iounmap((void *)rio_base);
err6:
	iounmap((void *)io_base);
err5:
	
err9:
	cdev_del(my_cdev);
err1:
	unregister_chrdev_region(devt, device_minor_count);
err0:
	return ret;
}

static int driver_remove(struct platform_device *pdev)
{
	printk("devtest: device_exit\n");

	free_irq(irq1, NULL);
	free_irq(irq2, NULL); 
	irq1_enabled = 0;
	irq2_enabled = 0;

	iounmap((void *)pads_base);
	iounmap((void *)rio_base);
	iounmap((void *)io_base);

	cdev_del(my_cdev);
	unregister_chrdev_region(devt, device_minor_count);

	return 0;
}

static int driver_suspend(struct platform_device *pdev, pm_message_t pm)
{
	return 0;
}

static int driver_resume(struct platform_device *pdev)
{
	return 0;
}

struct platform_driver my_pdev_driver = {
	.probe          = driver_probe,
	.remove         = driver_remove,
	.suspend        = driver_suspend,
	.resume         = driver_resume,
	.driver         = {
		.name   = DEVICE_NAME,
		.owner  = THIS_MODULE,
		.of_match_table = my_pdev_of_match,
	},
};
