SKSEPluginLoad(const SKSE::LoadInterface* skse)
{
    Init(skse);
    logs::info("Hello SKSE Template");
    return true;
}