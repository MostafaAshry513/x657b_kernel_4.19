/*
* Copyright (C) 2011-2014 MediaTek Inc.
*
* This program is free software: you can redistribute it and/or modify it under the terms of the
* GNU General Public License version 2 as published by the Free Software Foundation.
*
* This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
* without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
* See the GNU General Public License for more details.
*
* You should have received a copy of the GNU General Public License along with this program.
* If not, see <http://www.gnu.org/licenses/>.
*/

#ifdef DFT_TAG
#undef DFT_TAG
#endif
#define DFT_TAG         "[WCN-MOD-INIT]"

#include "wmt_detect.h"
#include "conn_drv_init.h"
#include "common_drv_init.h"
#include "fm_drv_init.h"
#include "wlan_drv_init.h"
#include "bluetooth_drv_init.h"
#include "gps_drv_init.h"
#include <linux/mutex.h>

#if (MTK_WCN_REMOVE_KO)
static DEFINE_MUTEX(gConnInitLock);

static int __do_connectivity_driver_init(int chip_id)
{
	int i_ret = 0;
	int tmp_ret = 0;

	tmp_ret = do_common_drv_init(chip_id);
	if (tmp_ret) {
		WMT_DETECT_PR_ERR("do common driver not ready, ret:%d\n abort!\n", tmp_ret);
		return tmp_ret;
	}

	/*
	 * Only common and wlan decide the result. wmt_loader sets
	 * vendor.connsys.driver.ready=yes only when this call returns 0, and
	 * that property is what starts wlan_assistant, so a failure in bt, gps
	 * or fm must not make the whole connectivity init look failed.
	 */
	tmp_ret = do_bluetooth_drv_init(chip_id);
	if (tmp_ret)
		WMT_DETECT_PR_ERR("do bluetooth module init failed, ret:%d\n", tmp_ret);

	tmp_ret = do_gps_drv_init(chip_id);
	if (tmp_ret)
		WMT_DETECT_PR_ERR("do gps module init failed, ret:%d\n", tmp_ret);

	tmp_ret = do_fm_drv_init(chip_id);
	if (tmp_ret)
		WMT_DETECT_PR_ERR("do fm module init failed, ret:%d\n", tmp_ret);

	tmp_ret = do_wlan_drv_init(chip_id);
	if (tmp_ret) {
		WMT_DETECT_PR_ERR("do wlan module init failed, ret:%d\n", tmp_ret);
		i_ret += tmp_ret;
	}

	return i_ret;
}

/*
 * Two callers can reach this: the userspace ioctl COMBO_IOCTL_DO_MODULE_INIT on
 * /dev/wmtdetect (wmt_loader), and the built-in self init scheduled by
 * wmt_detect.c. Hold the lock across the whole init so the second caller waits
 * for the first and then returns 0, instead of running the init twice.
 */
int do_connectivity_driver_init(int chip_id)
{
	static int init_before;
	int i_ret;

	mutex_lock(&gConnInitLock);
	if (init_before) {
		i_ret = 0;
	} else {
		init_before = 1;
		i_ret = __do_connectivity_driver_init(chip_id);
	}
	mutex_unlock(&gConnInitLock);

	return i_ret;
}
#endif

