using Microsoft.Extensions.Configuration.Memory;

namespace FingerprintService.Configuration;

/// <summary>
/// Reads the .env file (KEY=VALUE lines) in the service folder. It is added as
/// the lowest priority source, so real environment variables always win.
/// Docker passes the same file through docker compose instead.
/// </summary>
public static class EnvFile
{
    public static void Add(ConfigurationManager configuration, IHostEnvironment environment)
    {
        string path = Path.Combine(environment.ContentRootPath, ".env");

        if (!File.Exists(path))
        {
            if (environment.IsDevelopment())
            {
                Console.WriteLine($".env tidak ditemukan: {path} (salin dari .env.example)");
            }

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
