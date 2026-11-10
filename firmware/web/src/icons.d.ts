declare module 'enenra-icons' {
  type Catalogue = typeof import('../../presentation/icons/catalog.json');
  export type IconName = keyof Catalogue['icons'];
  export const icons: Record<IconName, { symbol: string; viewBox: string }>;
  type WeatherIcon = Extract<IconName, `weather.${string}`>;
  export const weatherIcons: {
    [Key in WeatherIcon as Key extends `weather.${infer Name}` ? Name : never]: Key;
  };
}
