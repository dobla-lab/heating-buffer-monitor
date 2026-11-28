/*
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef APP_MEASURING_POINT_H_
#define APP_MEASURING_POINT_H_

/*
 * The Measuring Points of the Buffer Tank. The order matches the `position`
 * enum of the heating,measuring-point binding, so DT_ENUM_IDX() maps onto it.
 */
enum measuring_point_position {
	MEASURING_POINT_TOP,
	MEASURING_POINT_MIDDLE,
	MEASURING_POINT_BOTTOM,
	MEASURING_POINT_COUNT,
};

static inline const char *measuring_point_name(enum measuring_point_position position)
{
	switch (position) {
	case MEASURING_POINT_TOP:
		return "top";
	case MEASURING_POINT_MIDDLE:
		return "middle";
	case MEASURING_POINT_BOTTOM:
		return "bottom";
	default:
		return "?";
	}
}

#endif /* APP_MEASURING_POINT_H_ */
