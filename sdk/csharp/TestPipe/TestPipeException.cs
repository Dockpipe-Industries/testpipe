namespace TestPipe;

public enum ErrorCode
{
    Invalid = 1,
    State = 2,
    Duplicate = 3,
    Capacity = 4,
    Internal = 5
}

public sealed class TestPipeException : Exception
{
    public ErrorCode Code { get; }

    internal TestPipeException(ErrorCode code) : base($"TestPipe operation failed ({code})")
    {
        Code = code;
    }
}
