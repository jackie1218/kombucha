@ stdcall D3DX11CheckVersion(long long)
@ stdcall -import D3DX11CompileFromFileA(str ptr ptr str str long long ptr ptr ptr ptr)
@ stdcall -import D3DX11CompileFromFileW(wstr ptr ptr str str long long ptr ptr ptr ptr)
@ stdcall -import D3DX11CompileFromMemory(ptr long str ptr ptr str str long long ptr ptr ptr ptr)
@ stdcall D3DX11CompileFromResourceA(long str str ptr ptr str str long long ptr ptr ptr ptr) d3dx11_43.D3DX11CompileFromResourceA
@ stdcall D3DX11CompileFromResourceW(long wstr wstr ptr ptr str str long long ptr ptr ptr ptr) d3dx11_43.D3DX11CompileFromResourceW
@ stdcall D3DX11ComputeNormalMap(ptr ptr long long float ptr) d3dx11_43.D3DX11ComputeNormalMap
@ stdcall D3DX11CreateAsyncCompilerProcessor(str ptr ptr str str long long ptr ptr ptr) d3dx11_43.D3DX11CreateAsyncCompilerProcessor
@ stdcall -import D3DX11CreateAsyncFileLoaderA(str ptr)
@ stdcall -import D3DX11CreateAsyncFileLoaderW(wstr ptr)
@ stdcall -import D3DX11CreateAsyncMemoryLoader(ptr long ptr)
@ stdcall -import D3DX11CreateAsyncResourceLoaderA(long str ptr)
@ stdcall -import D3DX11CreateAsyncResourceLoaderW(long wstr ptr)
@ stdcall D3DX11CreateAsyncShaderPreprocessProcessor(str ptr ptr ptr ptr ptr) d3dx11_43.D3DX11CreateAsyncShaderPreprocessProcessor
@ stdcall D3DX11CreateAsyncShaderResourceViewProcessor(ptr ptr ptr) d3dx11_43.D3DX11CreateAsyncShaderResourceViewProcessor
@ stdcall D3DX11CreateAsyncTextureInfoProcessor(ptr ptr) d3dx11_43.D3DX11CreateAsyncTextureInfoProcessor
@ stdcall D3DX11CreateAsyncTextureProcessor(ptr ptr ptr) d3dx11_43.D3DX11CreateAsyncTextureProcessor
@ stdcall D3DX11CreateShaderResourceViewFromFileA(ptr str ptr ptr ptr ptr) d3dx11_43.D3DX11CreateShaderResourceViewFromFileA
@ stdcall D3DX11CreateShaderResourceViewFromFileW(ptr wstr ptr ptr ptr ptr) d3dx11_43.D3DX11CreateShaderResourceViewFromFileW
@ stdcall -import D3DX11CreateShaderResourceViewFromMemory(ptr ptr long ptr ptr ptr ptr)
@ stdcall D3DX11CreateShaderResourceViewFromResourceA(ptr long str ptr ptr ptr ptr) d3dx11_43.D3DX11CreateShaderResourceViewFromResourceA
@ stdcall D3DX11CreateShaderResourceViewFromResourceW(ptr long wstr ptr ptr ptr ptr) d3dx11_43.D3DX11CreateShaderResourceViewFromResourceW
@ stdcall -import D3DX11CreateTextureFromFileA(ptr str ptr ptr ptr ptr)
@ stdcall -import D3DX11CreateTextureFromFileW(ptr wstr ptr ptr ptr ptr)
@ stdcall -import D3DX11CreateTextureFromMemory(ptr ptr long ptr ptr ptr ptr)
@ stdcall -import D3DX11CreateTextureFromResourceA(ptr long str ptr ptr ptr ptr)
@ stdcall -import D3DX11CreateTextureFromResourceW(ptr long wstr ptr ptr ptr ptr)
@ stdcall D3DX11CreateThreadPump(long long ptr) d3dx11_43.D3DX11CreateThreadPump
@ stdcall -import D3DX11FilterTexture(ptr ptr long long)
@ stdcall -import D3DX11GetImageInfoFromFileA(str ptr ptr ptr)
@ stdcall -import D3DX11GetImageInfoFromFileW(wstr ptr ptr ptr)
@ stdcall -import D3DX11GetImageInfoFromMemory(ptr long ptr ptr ptr)
@ stdcall -import D3DX11GetImageInfoFromResourceA(long str ptr ptr ptr)
@ stdcall -import D3DX11GetImageInfoFromResourceW(long wstr ptr ptr ptr)
@ stdcall -import D3DX11LoadTextureFromTexture(ptr ptr ptr ptr)
@ stdcall D3DX11PreprocessShaderFromFileA(str ptr ptr ptr ptr ptr ptr) d3dx11_43.D3DX11PreprocessShaderFromFileA
@ stdcall D3DX11PreprocessShaderFromFileW(wstr ptr ptr ptr ptr ptr ptr) d3dx11_43.D3DX11PreprocessShaderFromFileW
@ stdcall D3DX11PreprocessShaderFromMemory(ptr long str ptr ptr ptr ptr ptr ptr) d3dx11_43.D3DX11PreprocessShaderFromMemory
@ stdcall D3DX11PreprocessShaderFromResourceA(long str str ptr ptr ptr ptr ptr ptr) d3dx11_43.D3DX11PreprocessShaderFromResourceA
@ stdcall D3DX11PreprocessShaderFromResourceW(long wstr wstr ptr ptr ptr ptr ptr ptr) d3dx11_43.D3DX11PreprocessShaderFromResourceW
@ stdcall D3DX11SHProjectCubeMap(ptr long ptr ptr ptr ptr) d3dx11_43.D3DX11SHProjectCubeMap
@ stdcall -import D3DX11SaveTextureToFileA(ptr ptr long str)
@ stdcall -import D3DX11SaveTextureToFileW(ptr ptr long wstr)
@ stdcall -import D3DX11SaveTextureToMemory(ptr ptr long ptr long)
