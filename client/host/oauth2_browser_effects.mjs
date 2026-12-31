export function createOAuth2BrowserEffects({ environment = globalThis } = {}) {
  return {
    readQuery(key) {
      return new environment.URL(environment.location).searchParams.get(key);
    },
    containsCallbackQuery(callbackUrl) {
      const expected = new environment.URL(callbackUrl);
      const current = new environment.URL(environment.location);
      let missing = false;
      expected.searchParams.forEach((value, key) => {
        if (current.searchParams.getAll(key).indexOf(value) === -1) missing = true;
      });
      return !missing;
    },
    removeCallbackQuery() {
      try {
        const url = new environment.URL(environment.location);
        url.searchParams.delete('state');
        url.searchParams.delete('code');
        url.searchParams.delete('oauth2');
        environment.history.replaceState({}, environment.document.title, url);
      } catch (error) {
        environment.console.error(error);
      }
    },
    encodeComponent(value) {
      return environment.encodeURIComponent(value);
    },
    navigate(url) {
      try {
        environment.location = url;
      } catch (error) {
        environment.console.error(error);
      }
    },
  };
}
