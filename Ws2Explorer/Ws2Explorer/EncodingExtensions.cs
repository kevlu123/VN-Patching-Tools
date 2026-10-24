using System.Text;

namespace Ws2Explorer;

/// <summary>
/// Extensions for the <see cref="Encoding"/> class.
/// </summary>
public static class EncodingExtensions
{
    /// <summary>
    /// Gets a pretty name for the encoding.
    /// </summary>
    /// <param name="encoding"></param>
    /// <returns></returns>
    public static string GetPrettyEncodingName(this Encoding encoding)
    {
        if (encoding == SjisEncoding.Encoding)
        {
            return "Shift-JIS";
        }
        else if (encoding == GbkEncoding.Encoding)
        {
            return "GBK";
        }
        else if (encoding is UTF8Encoding)
        {
            return "UTF-8";
        }
        else if (encoding is UnicodeEncoding)
        {
            return "UTF-16";
        }
        else
        {
            return encoding.EncodingName;
        }
    }
}
