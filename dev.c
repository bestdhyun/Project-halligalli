#include <linux/module.h>
#include <linux/platform_device.h>

extern struct platform_driver my_hcsr04_driver;
extern struct platform_driver my_buzzer_driver;
extern struct platform_driver my_pdev_driver;

static struct platform_driver * const my_drivers[] = {
    &my_pdev_driver,
    &my_buzzer_driver,
    &my_hcsr04_driver,
};


static int __init all_init(void)
{
    int ret;
    
    ret = platform_register_drivers(my_drivers, ARRAY_SIZE(my_drivers));
	if(ret) {
		printk("platform_driver_register failed (ret=%d)\n", ret);
	}

    return ret;
}

static void __exit all_exit(void)
{
    printk("devtest: platform_device_exit\n");
    
    platform_unregister_drivers(my_drivers, ARRAY_SIZE(my_drivers));
}

module_init(all_init);
module_exit(all_exit);

MODULE_LICENSE("GPL");