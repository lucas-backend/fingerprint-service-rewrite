using Microsoft.Extensions.Configuration.Memory;

namespace FingerprintService.Configuration;

/// <summary>
/// Reads the limen backend's .env file (KEY=VALUE lines) when LIMEN_ENV_FILE is
/// set. It is added as the lowest priority source, so real environment variables
/// always win.
/// </summary>
public static class LimenEnvFile
{
    public static void Add(ConfigurationManager configuration)
    {
        string? path = configuration["LIMEN_ENV_FILE"];

        if (string.IsNullOrWhiteSpace(path))
        {
            return;
        }

        if (!File.Exists(path))
        {
            Console.WriteLine($"LIMEN_ENV_FILE tidak ditemukan: {Path.GetFullPath(path)}");
            return;
        }

        var values = new Dictionary<string, string?>(StringComparer.OrdinalIgnoreCase);

        foreach (string line in File.ReadLines(path))
        {
            string entry = line.Trim();
            int separator = entry.IndexOf('=');

            if (entry.StartsWith('#') || separator <= 0)
            {
                continue;
            }

            string value = entry[(separator + 1)..].Trim();

            if (value.Length >= 2 && value[0] == value[^1] && (value[0] == '"' || value[0] == '\''))
            {
                value = value[1..^1];
            }

            values[entry[..separator].Trim()] = value;
        }

        ((IConfigurationBuilder)configuration).Sources.Insert(
            0, new MemoryConfigurationSource { InitialData = values });
    }
}
