#include <windows.h>
#include <stdio.h>
static void fail(const char *name) {
    char path[MAX_PATH], dir[MAX_PATH];
    if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",dir,MAX_PATH)) {
        snprintf(path,sizeof(path),"%s\\graphics-guard.txt",dir);
        FILE *f=fopen(path,"a"); if(f){fprintf(f,"Unexpected D3DX call: %s\n",name);fclose(f);}
    }
    ExitProcess(91);
}
__declspec(dllexport) void D3DXCreateCubeTexture(void) { fail("D3DXCreateCubeTexture"); }
__declspec(dllexport) void D3DXCreateTexture(void) { fail("D3DXCreateTexture"); }
__declspec(dllexport) void D3DXCreateTextureFromFileExA(void) { fail("D3DXCreateTextureFromFileExA"); }
__declspec(dllexport) void D3DXCreateVolumeTexture(void) { fail("D3DXCreateVolumeTexture"); }
__declspec(dllexport) void D3DXFilterTexture(void) { fail("D3DXFilterTexture"); }
__declspec(dllexport) void D3DXLoadSurfaceFromSurface(void) { fail("D3DXLoadSurfaceFromSurface"); }
__declspec(dllexport) void D3DXMatrixInverse(void) { fail("D3DXMatrixInverse"); }
__declspec(dllexport) void D3DXMatrixMultiply(void) { fail("D3DXMatrixMultiply"); }
__declspec(dllexport) void D3DXMatrixScaling(void) { fail("D3DXMatrixScaling"); }
__declspec(dllexport) void D3DXMatrixTranslation(void) { fail("D3DXMatrixTranslation"); }
__declspec(dllexport) void D3DXMatrixTranspose(void) { fail("D3DXMatrixTranspose"); }
