using System.Runtime.InteropServices;

namespace TestPipe;

internal sealed class ReportHandle : SafeHandle
{
    public ReportHandle() : base(IntPtr.Zero, ownsHandle: true) { }

    public override bool IsInvalid => handle == IntPtr.Zero;

    protected override bool ReleaseHandle()
    {
        Native.Destroy(handle);
        return true;
    }
}
