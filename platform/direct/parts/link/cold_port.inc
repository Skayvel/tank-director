struct ColdServer {
    uint8_t *base=static_cast<uint8_t *>(s_bound.engine);
    uint8_t *object=base+layout::server;
    IServer *api=reinterpret_cast<IServer *>(object);
    bool bound() const {
        return layout::valid(base,s_bound.engineSize,reinterpret_cast<uintptr_t>(base)) &&
               *reinterpret_cast<uint8_t **>(object)==base+layout::vtable;
    }
    int capacity() const { return api->GetMaxClients(); }
    int minimum() const { return *reinterpret_cast<int *>(object+layout::lower); }
    int upper() const { return *reinterpret_cast<int *>(object+layout::upper); }
    int connected() const { return api->GetNumClients(); }
    int count() const { return api->GetClientCount(); }
    bool active() const { return api->IsActive() || api->IsLoading(); }
    void setUpper(int value) { *reinterpret_cast<int *>(object+layout::upper)=value; }
    void set(int value) {
        using Setter=void (__thiscall *)(void *,int);
        auto setter=reinterpret_cast<Setter>(base+layout::setter);
        setter(object,value);
    }
};
