using System.Text;

namespace Ws2Explorer;

/// <summary>
/// Provides an instance of the GBK encoding.
/// </summary>
public static class GbkEncoding
{
    /// <summary>
    /// Gets an instance of the GBK encoding.
    /// </summary>
    public static Encoding Encoding { get; }

    static GbkEncoding()
    {
        Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);
        Encoding = Encoding.GetEncoding("gbk");
    }
}
