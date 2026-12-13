@ cdecl -arch=arm ?DXConstOverArray@@YAXPAVDXPMSAMPLE@@ABV1@K@Z(ptr ptr long) dx_const_over_array
@ stdcall -arch=i386 ?DXConstOverArray@@YGXPAVDXPMSAMPLE@@ABV1@K@Z(ptr ptr long) dx_const_over_array
@ cdecl -arch=win64 ?DXConstOverArray@@YAXPEAVDXPMSAMPLE@@AEBV1@K@Z(ptr ptr long) dx_const_over_array
@ cdecl -arch=arm ?DXConstUnderArray@@YAXPAVDXPMSAMPLE@@ABV1@K@Z(ptr ptr long) dx_const_under_array
@ stdcall -arch=i386 ?DXConstUnderArray@@YGXPAVDXPMSAMPLE@@ABV1@K@Z(ptr ptr long) dx_const_under_array
@ cdecl -arch=win64 ?DXConstUnderArray@@YAXPEAVDXPMSAMPLE@@AEBV1@K@Z(ptr ptr long) dx_const_under_array
@ cdecl -arch=arm ?DXDitherArray@@YAXPBUDXDITHERDESC@@@Z(ptr) dx_dither_array
@ stdcall -arch=i386 ?DXDitherArray@@YGXPBUDXDITHERDESC@@@Z(ptr) dx_dither_array
@ cdecl -arch=win64 ?DXDitherArray@@YAXPEBUDXDITHERDESC@@@Z(ptr) dx_dither_array
@ cdecl -arch=arm ?DXLinearInterpolateArray@@YAXPBVDXBASESAMPLE@@PAUDXLIMAPINFO@@PAV1@K@Z(ptr ptr ptr long) dx_linear_interpolate_array
@ stdcall -arch=i386 ?DXLinearInterpolateArray@@YGXPBVDXBASESAMPLE@@PAUDXLIMAPINFO@@PAV1@K@Z(ptr ptr ptr long) dx_linear_interpolate_array
@ cdecl -arch=win64 ?DXLinearInterpolateArray@@YAXPEBVDXBASESAMPLE@@PEAUDXLIMAPINFO@@PEAV1@K@Z(ptr ptr ptr long) dx_linear_interpolate_array
@ cdecl -arch=arm ?DXOverArray@@YAXPAVDXPMSAMPLE@@PBV1@K@Z(ptr ptr long) dx_over_array
@ stdcall -arch=i386 ?DXOverArray@@YGXPAVDXPMSAMPLE@@PBV1@K@Z(ptr ptr long) dx_over_array
@ cdecl -arch=win64 ?DXOverArray@@YAXPEAVDXPMSAMPLE@@PEBV1@K@Z(ptr ptr long) dx_over_array
@ cdecl -arch=arm ?DXOverArrayMMX@@YAXPAVDXPMSAMPLE@@PBV1@K@Z(ptr ptr long) dx_over_array
@ stdcall -arch=i386 ?DXOverArrayMMX@@YGXPAVDXPMSAMPLE@@PBV1@K@Z(ptr ptr long) dx_over_array
@ cdecl -arch=win64 ?DXOverArrayMMX@@YAXPEAVDXPMSAMPLE@@PEBV1@K@Z(ptr ptr long) dx_over_array
@ stdcall -private DllCanUnloadNow()
@ stdcall DllEnumClassObjects(long ptr ptr)
@ stdcall -private DllGetClassObject(ptr ptr ptr)
@ stdcall -private DllRegisterServer()
@ stdcall -private DllUnregisterServer()
