using System.Collections.Concurrent;

namespace CPUSim;

// The simulator has exactly one mutation owner. UI commands are queued and
// executed on this dedicated thread; WPF only reads the published snapshot.
internal sealed class SimulatorWorker : IDisposable
{
    private readonly IntPtr handle;
    private readonly BlockingCollection<Action> commands = new();
    private readonly AutoResetEvent wake = new(false);
    private readonly Thread thread;
    private volatile bool running;
    private volatile bool stopping;
    private bool disposed;

    public event Action? SnapshotReady;
    public event Action<string>? WorkerError;

    public SimulatorWorker(IntPtr nativeHandle)
    {
        handle = nativeHandle;
        thread = new Thread(Loop) { IsBackground = true, Name = "CPUSim worker" };
        thread.Start();
        Enqueue(Publish);
    }

    public void SetRunning(bool value) { Enqueue(() => { running = value; Publish(); }); }
    public void Step() { Enqueue(() => { running = false; Native.cpusim_step(handle); Publish(); }); }
    public void Reset() { Enqueue(() => { running = false; Native.cpusim_reset(handle); Publish(); }); }
    public void Refresh() { Enqueue(Publish); }
    public void AddGate(int type,int x,int y,string name) { Enqueue(() => { if(Native.cpusim_add_gate(handle,type,x,y,name)>=0)Publish(); }); }
    public void Connect(int from,int to,int input) { Enqueue(() => { if(Native.cpusim_connect(handle,from,to,input)!=0)Publish(); }); }
    public Task<int> CreateChipAsync(int[] ids,int x,int y,string name) => InvokeAsync(() => { int count=Native.cpusim_create_chip(handle,ids, x,y,name);Publish();return count; });
    public Task<int> DuplicateChipAsync(int gate,int x,int y,string name) => InvokeAsync(() => { int count=Native.cpusim_duplicate_chip(handle,gate,x,y,name);Publish();return count; });
    public Task<bool> CommitChipEditorAsync() => InvokeAsync(() => Native.cpusim_chip_editor_commit(handle) != 0);


    public Task<bool> LoadAsync(string path) => InvokeAsync(() =>
    {
        bool ok = Native.cpusim_load(handle, path) != 0;
        Publish();
        return ok;
    });

    public Task<bool> SaveAsync(string path) => InvokeAsync(() => Native.cpusim_save(handle, path) != 0);

    private bool Enqueue(Action action)
    {
        if (stopping) return false;
        try
        {
            commands.Add(action);
            wake.Set();
            return true;
        }
        catch (ObjectDisposedException) { return false; }
        catch (InvalidOperationException) { return false; }
    }

    private Task<T> InvokeAsync<T>(Func<T> action)
    {
        var completion = new TaskCompletionSource<T>(TaskCreationOptions.RunContinuationsAsynchronously);
        if (!Enqueue(() =>
        {
            try { completion.TrySetResult(action()); }
            catch (Exception ex) { completion.TrySetException(ex); }
        }))
            completion.TrySetCanceled();
        return completion.Task;
    }

    private void RaiseError(string message)
    {
        var handlers = WorkerError;
        if (handlers == null) return;
        foreach (Action<string> handler in handlers.GetInvocationList())
        {
            try { handler(message); }
            catch { /* UI shutdown must never terminate the simulator worker. */ }
        }
    }

    private void Publish()
    {
        if (Native.cpusim_capture(handle) == 0)
        {
            running = false;
            RaiseError("Snapshot capture failed; simulation paused.");
            return;
        }

        var handlers = SnapshotReady;
        if (handlers == null) return;
        foreach (Action handler in handlers.GetInvocationList())
        {
            try { handler(); }
            catch { /* A detached UI notification is best-effort. */ }
        }
    }

    private void Loop()
    {
        var clock = System.Diagnostics.Stopwatch.StartNew();
        long nextTick = clock.ElapsedMilliseconds;
        while (true)
        {
            while (commands.TryTake(out var command))
            {
                try { command(); }
                catch (Exception ex) { RaiseError(ex.Message); }
            }

            if (stopping) break;

            long now = clock.ElapsedMilliseconds;
            if (running && now >= nextTick)
            {
                if (Native.cpusim_step(handle) == 0)
                {
                    running = false;
                    RaiseError("Simulation stopped.");
                }
                Publish();
                nextTick = now + 16;
                continue;
            }

            int wait = running ? (int)Math.Clamp(nextTick - now, 1, 16) : Timeout.Infinite;
            wake.WaitOne(wait);
        }

        // Complete any command accepted just before shutdown. No accepted
        // asynchronous operation is left waiting forever.
        while (commands.TryTake(out var finalCommand))
        {
            try { finalCommand(); }
            catch (Exception ex) { RaiseError(ex.Message); }
        }
    }

    public void Dispose()
    {
        if (disposed) return;
        disposed = true;
        stopping = true;
        running = false;
        try { commands.CompleteAdding(); } catch (ObjectDisposedException) { }
        try { wake.Set(); } catch (ObjectDisposedException) { }
        if (Thread.CurrentThread != thread) thread.Join();
        commands.Dispose();
        wake.Dispose();
    }
}
